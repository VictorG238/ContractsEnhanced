#include "timer.h"

#include <windows.h>

#include <cstring>

#include "../common/timer_patch.h"
#include "../common/game_build.h"
#include "fix.h"

namespace contracts {
namespace {

constexpr uintptr_t kCreateReturn = 0x5e3823;
constexpr uintptr_t kUpdateBegin = 0x41e1f0;
constexpr uintptr_t kUpdateEnd = 0x41e47e;
constexpr uintptr_t kTimerContextAddress = 0x41e351;
constexpr uintptr_t kFtolAddress = 0x5fc8e0;
const void* g_originalFtol = nullptr;
volatile LONG g_attempted = 0;
volatile LONG g_reportedCaller = 0;

extern "C" int32_t __cdecl AccumulateTimerTicks(const uint8_t* instance, double ticks) {
    thread_local TickAccumulator accumulator;
    uint32_t clock;
    std::memcpy(&clock, instance + kTimerClockOffset, sizeof clock);
    return accumulator.Next(instance, clock, ticks);
}

// Entry has the original _ftol ABI: ST(0) holds ticks, ST(1) the scaled delta, and ESI the timer.
// Take the double conversion and C++ calculations in a private floating-point environment.
// Restore the full original state before popping the ticks or handing them to the original _ftol.
extern "C" __declspec(naked) void TimerTickStub() {
    __asm {
        sub esp, 544
        lea eax, [esp+31]
        and eax, -16
        mov [esp], eax
        fxsave [eax]
        fninit
        mov dword ptr [esp+4], 1f80h
        ldmxcsr [esp+4]
        fld tbyte ptr [eax+32]        ; saved x87 ST(0)
        fstp qword ptr [esp+8]       ; ticks as double
        push dword ptr [esp+12]      ; high double word
        push dword ptr [esp+12]      ; low double word (after previous push)
        push esi
        call AccumulateTimerTicks
        add esp, 12
        mov ecx, [esp]
        fxrstor [ecx]
        add esp, 544
        cmp eax, -1
        je use_original
        fstp st(0)
        xor edx, edx
        ret
    use_original:
        jmp dword ptr [g_originalFtol]
    }
}

void OnDirect3DCreate(const FixContext& context, uintptr_t caller) {
    if (caller != kCreateReturn) {
        if (InterlockedCompareExchange(&g_attempted, 0, 0) == 0 &&
            InterlockedCompareExchange(&g_reportedCaller, 1, 0) == 0)
            context.log("timer: unrecognized Direct3DCreate8 caller (%p)", reinterpret_cast<void*>(caller));
        return;
    }
    if (InterlockedCompareExchange(&g_attempted, 1, 0) != 0) return;
    const HMODULE image = GetModuleHandleW(nullptr);
    if (!IsSupportedGameExecutable()) {
        context.log("timer: executable base or SHA-256 differs, or the file could not be verified");
        return;
    }

    const TimerCallSite site = {reinterpret_cast<uint8_t*>(kTimerContextAddress), kTimerContext,
                                reinterpret_cast<const uint8_t*>(kFtolAddress), image,
                                kUpdateBegin, kUpdateEnd, true};
    if (const char* error = InstallTimerRedirect(site)) {
        context.log("timer: %s", error);
    } else {
        context.log("timer: experimental sub-tick clock accumulation enabled (Steam 1.0.0.175)");
    }
}

}  // namespace

int32_t TickAccumulator::Next(const void* instance, uint32_t clock, double ticks) {
    if (!(ticks >= 0.0 && ticks <= kMaxNormalTicks)) {
        instance_ = nullptr;
        fraction_ = 0.0;
        return kUseOriginal;
    }
    if (instance != instance_ || clock != expectedClock_) fraction_ = 0.0;

    const double sum = ticks + fraction_;
    const auto whole = static_cast<int32_t>(sum);
    fraction_ = sum - whole;
    instance_ = instance;
    expectedClock_ = clock + static_cast<uint32_t>(whole);
    return whole;
}

const char* InstallTimerRedirect(const TimerCallSite& site) {
    return RedirectTimerCall(site, &TimerTickStub, g_originalFtol);
}

extern const Fix kTimerFix = {L"timer", nullptr, nullptr, OnDirect3DCreate};

}  // namespace contracts
