#include <windows.h>

#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

#include "../../src/common/timer_patch.h"
#include "../../src/fixes/timer.h"

namespace {

using namespace contracts;

int g_failures = 0;
constexpr float kTicksPerSecond = 1024.0f;

void Check(bool condition, const char* description) {
    if (condition) return;
    std::printf("FAIL: %s\n", description);
    ++g_failures;
}

struct Harness {
    uint8_t* page = nullptr;
    uint8_t* sequence = nullptr;
    uint8_t* ftol = nullptr;
    uint8_t expected[sizeof kTimerContext]{};
    uint8_t object[kTimerScaleOffset + sizeof(float)]{};

    ~Harness() {
        if (page) VirtualFree(page, 0, MEM_RELEASE);
    }

    bool Initialize() {
        page = static_cast<uint8_t*>(VirtualAlloc(nullptr, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        if (!page) return false;
        sequence = page + 0x101;  // The opcode is one byte before the aligned rel32 operand.
        ftol = page + 0x800;
        std::memcpy(ftol, kTimerFtolCode, sizeof kTimerFtolCode);
        std::memcpy(expected, kTimerContext, sizeof expected);
        const uintptr_t scale = reinterpret_cast<uintptr_t>(&kTicksPerSecond);
        std::memcpy(expected + 8, &scale, sizeof scale);
        const auto next = reinterpret_cast<uintptr_t>(sequence + kTimerOperandOffset + 4);
        const auto rel32 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ftol) - next);
        std::memcpy(expected + kTimerOperandOffset, &rel32, sizeof rel32);
        std::memcpy(sequence, expected, sizeof expected);
        sequence[sizeof expected] = 0xc3;
        const float scaleFactor = 1.0f;
        std::memcpy(object + kTimerScaleOffset, &scaleFactor, sizeof scaleFactor);

        DWORD old = 0;
        return VirtualProtect(page, 4096, PAGE_EXECUTE_READ, &old) &&
            FlushInstructionCache(GetCurrentProcess(), page, 4096);
    }

    TimerCallSite Site() const {
        const auto address = reinterpret_cast<uintptr_t>(sequence);
        return {sequence, expected, ftol, page, address, address + sizeof expected + 1, false};
    }

    uint32_t Run(unsigned fps, unsigned seconds) {
        constexpr uint32_t start = 151216;
        std::memcpy(object + kTimerClockOffset, &start, sizeof start);
        const double delta = 1.0 / fps;
        uint8_t* code = sequence;
        uint8_t* instance = object;
        for (unsigned frame = 0; frame < fps * seconds; ++frame) {
            __asm {
                push esi
                mov esi, instance
                fld qword ptr delta
                call code
                pop esi
            }
        }
        uint32_t clock;
        std::memcpy(&clock, object + kTimerClockOffset, sizeof clock);
        return clock - start;
    }

    float Delta() const {
        float delta;
        std::memcpy(&delta, object + kTimerDeltaOffset, sizeof delta);
        return delta;
    }
};

// Run the exact simulated call without widening the x87 operand to a C++ double.
uint64_t CallConversion(const uint8_t* target, const uint8_t* object, const uint8_t* extended) {
    uint32_t returnedLow = 0, returnedHigh = 0;
    double preserved = 0.0;
    __asm {
        push esi
        mov esi, object
        fld1
        mov eax, extended
        fld tbyte ptr [eax]
        call target
        mov returnedLow, eax
        mov returnedHigh, edx
        fstp qword ptr preserved
        pop esi
    }
    Check(preserved == 1.0, "conversion keeps the second x87 stack value");
    return (uint64_t{returnedHigh} << 32) | returnedLow;
}

uint8_t* g_code;
uint8_t* g_object;
uint32_t g_xmmIn[32], g_xmmOut[32];
uint32_t g_ebx, g_esi, g_edi, g_ebp, g_mxcsr;
uint16_t g_cw;
const double g_delta = 1.0 / 120.0;
volatile LONG g_workerStarted = 0;
volatile LONG g_workerStop = 0;

__declspec(naked) void WorkerLoop() {
    __asm {
        mov g_workerStarted, 1
    poll:
        mov eax, g_workerStop
        test eax, eax
        jz poll
        ret
    }
}

DWORD WINAPI RunWorker(void*) {
    WorkerLoop();
    return 0;
}

// Call the copied sequence with distinctive register values and capture them before the test compiler can use them.
__declspec(naked) void ProbeAbi() {
    __asm {
        push ebx
        push esi
        push edi
        push ebp
        mov ebx, 11111111h
        mov esi, g_object
        mov edi, 22222222h
        mov ebp, 33333333h
        movups xmm0, g_xmmIn
        movups xmm1, g_xmmIn+16
        movups xmm2, g_xmmIn+32
        movups xmm3, g_xmmIn+48
        movups xmm4, g_xmmIn+64
        movups xmm5, g_xmmIn+80
        movups xmm6, g_xmmIn+96
        movups xmm7, g_xmmIn+112
        fld qword ptr g_delta
        call g_code
        mov g_ebx, ebx
        mov g_esi, esi
        mov g_edi, edi
        mov g_ebp, ebp
        movups g_xmmOut, xmm0
        movups g_xmmOut+16, xmm1
        movups g_xmmOut+32, xmm2
        movups g_xmmOut+48, xmm3
        movups g_xmmOut+64, xmm4
        movups g_xmmOut+80, xmm5
        movups g_xmmOut+96, xmm6
        movups g_xmmOut+112, xmm7
        stmxcsr g_mxcsr
        fnstcw g_cw
        pop ebp
        pop edi
        pop esi
        pop ebx
        ret
    }
}

void CheckAccumulator() {
    TickAccumulator ticks;
    const int first = 1, second = 2;
    Check(ticks.Next(&first, 0, 0.75) == 0, "sub-tick frame carries its fraction");
    Check(ticks.Next(&first, 0, 0.0) == 0, "pause adds no ticks");
    Check(ticks.Next(&first, 0, 0.3) == 1, "fraction persists through pause");
    Check(ticks.Next(&first, 50, 0.99) == 0, "an external clock write clears fraction");
    Check(ticks.Next(&second, 50, 0.25) == 0, "changing instance clears fraction");
    Check(ticks.Next(&second, 50, -0.1) == TickAccumulator::kUseOriginal, "negative ticks use original conversion");
    Check(ticks.Next(&second, 50, 0.8) == 0, "exception clears fraction");
    Check(ticks.Next(&second, UINT32_MAX, 1.75) == 1, "clock wraps like the game integer add");
    Check(ticks.Next(&second, 0, 0.3) == 1, "clock wrap retains the fraction");
}

}  // namespace

int main() {
    CheckAccumulator();
    Harness harness;
    if (!harness.Initialize()) {
        Check(false, "allocate the isolated timer sequence");
        return 1;
    }

    Check(harness.Run(60, 10) == 17 * 600, "original conversion loses sub-ticks at 60 FPS");
    const float originalDelta = harness.Delta();
    Check(harness.Run(3000, 1) == 0, "original conversion drops every tick at 3000 FPS");

    TimerCallSite invalid = harness.Site();
    invalid.context -= 1;
    Check(InstallTimerRedirect(invalid) != nullptr, "refuse a misaligned operand");
    invalid = harness.Site();
    invalid.image = true;
    Check(InstallTimerRedirect(invalid) != nullptr, "refuse a private allocation when an image is required");
    uint8_t wrong[sizeof kTimerContext];
    std::memcpy(wrong, harness.expected, sizeof wrong);
    wrong[2] ^= 1;
    invalid = harness.Site();
    invalid.expected = wrong;
    Check(InstallTimerRedirect(invalid) != nullptr, "refuse changed sequence bytes");
    invalid = harness.Site();
    invalid.originalTarget += 1;
    Check(InstallTimerRedirect(invalid) != nullptr, "refuse an unexpected conversion target");
    HANDLE worker = CreateThread(nullptr, 0, RunWorker, nullptr, 0, nullptr);
    if (worker) {
        const ULONGLONG deadline = GetTickCount64() + 2000;
        while (!g_workerStarted && GetTickCount64() < deadline) Sleep(1);
        Check(g_workerStarted != 0, "the worker reached the protected range");
        if (g_workerStarted) {
            invalid = harness.Site();
            invalid.updateBegin = reinterpret_cast<uintptr_t>(&WorkerLoop);
            invalid.updateEnd = invalid.updateBegin + 32;
            const char* busy = InstallTimerRedirect(invalid);
            Check(busy && std::strstr(busy, "executing the patch site"), "refuse while another thread is in the update");
        }
        InterlockedExchange(&g_workerStop, 1);
        Check(WaitForSingleObject(worker, 2000) == WAIT_OBJECT_0, "resume the worker after refusal");
        CloseHandle(worker);
    } else {
        Check(false, "start a worker to test suspension");
    }
    Check(std::memcmp(harness.sequence, harness.expected, sizeof wrong) == 0, "refusals preserve all bytes");

    const char* error = InstallTimerRedirect(harness.Site());
    if (error) {
        std::printf("FAIL: install test redirect (%s)\n", error);
        return 1;
    }
    const size_t afterOperand = kTimerOperandOffset + 4;
    Check(std::memcmp(harness.sequence, harness.expected, kTimerOperandOffset) == 0 &&
          std::memcmp(harness.sequence + afterOperand, harness.expected + afterOperand,
                      sizeof wrong - afterOperand) == 0, "redirect changes only the rel32 operand");
    MEMORY_BASIC_INFORMATION page{};
    VirtualQuery(harness.sequence, &page, sizeof page);
    Check(page.Protect == PAGE_EXECUTE_READ, "redirect restores page protection");

    for (unsigned fps : {30u, 60u, 144u, 3000u}) {
        const auto advanced = harness.Run(fps, 5);
        Check(advanced >= 5119 && advanced <= 5120, "carried clock follows elapsed time within one tick");
        if (fps == 60) Check(harness.Delta() == originalDelta, "redirect preserves the published delta");
    }

    // A full-precision operand below 2^63 rounds to 2^63 as a double. The fallback must receive the
    // original 80-bit value so the 64-bit result stays 0x7fffffffffffffff, not integer indefinite.
    const uint8_t large[] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x3d, 0x40};
    const uint8_t nan[] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xc0, 0xff, 0x7f};
    for (const uint8_t* exceptional : {large, nan}) {
        const auto original = CallConversion(harness.ftol, harness.object, exceptional);
        // Read the redirected operand so the test calls the exact production bridge.
        uint32_t offset;
        std::memcpy(&offset, harness.sequence + kTimerOperandOffset, sizeof offset);
        const auto next = reinterpret_cast<uintptr_t>(harness.sequence + afterOperand);
        const auto target = reinterpret_cast<const uint8_t*>(next + offset);
        Check(CallConversion(target, harness.object, exceptional) == original,
              "fallback uses the original x87 conversion at full precision");
    }

    g_code = harness.sequence;
    g_object = harness.object;
    for (uint32_t i = 0; i < ARRAYSIZE(g_xmmIn); ++i) g_xmmIn[i] = 0xa0223040 + i;
    uint32_t originalMxcsr;
    uint16_t originalCw;
    __asm {
        stmxcsr originalMxcsr
        fnstcw originalCw
    }
    ProbeAbi();
    Check(g_ebx == 0x11111111 && g_esi == reinterpret_cast<uintptr_t>(g_object) &&
          g_edi == 0x22222222 && g_ebp == 0x33333333, "bridge preserves callee-saved registers");
    Check(std::memcmp(g_xmmIn, g_xmmOut, sizeof g_xmmIn) == 0, "bridge preserves XMM registers");
    Check((g_mxcsr & 0xffffffc0u) == (originalMxcsr & 0xffffffc0u) && g_cw == originalCw,
          "bridge preserves floating-point control words");

    return g_failures ? 1 : 0;
}
