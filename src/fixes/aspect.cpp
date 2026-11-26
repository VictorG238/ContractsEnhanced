#include "aspect.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>

#include "../common/code_patch.h"
#include "../common/game_build.h"
#include "fix.h"

namespace contracts {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr uintptr_t kCreateReturn = 0x5e3823;
constexpr uintptr_t kPacketFovCopy = 0x623a81;
constexpr uint8_t kPacketFovBytes[] = {
    0x8b, 0x4f, 0x58,                    // mov ecx, [edi+58h]   ZCAMERA angle
    0x89, 0x8e, 0x04, 0x01, 0x00, 0x00,  // mov [esi+104h], ecx  packet angle
};
// After the packet's vertical scale [esi+124h] is set (camera virtual +0x160 at 0x623ae8, or 1.0 at 0x623b1f).
constexpr uintptr_t kPacketAspectHook = 0x623b25;
constexpr uint8_t kPacketAspectBytes[] = {
    0x8b, 0x4f, 0x6c,                    // mov ecx, [edi+6Ch]
    0x89, 0x8e, 0xf0, 0x00, 0x00, 0x00,  // mov [esi+0F0h], ecx
};
constexpr uintptr_t kSysInterfaceAddress = 0x79457c;  // exported g_pSysInterface (RVA 0x39457c)

std::atomic<int> g_fovPercent{kFovDefault};
std::atomic<bool> g_correct{false};
std::atomic<bool> g_fovPatched{false};
std::atomic<bool> g_aspectPatched{false};
volatile LONG g_attempted = 0;

constexpr uint32_t kInvalidInput = 0xffffffffu;  // a NaN pattern no camera angle uses

uint32_t FloatBits(float value) {
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof bits);
    return bits;
}

float BitsFloat(uint32_t bits) {
    float value;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

}  // namespace

// The FOV stub caches the last gameplay angle it converted. Output is written before input, so a reader that sees
// the new input also sees its output; SetFovPercent invalidates the input.
extern "C" volatile uint32_t g_cameraFovInput = kInvalidInput;
extern "C" volatile uint32_t g_cameraFovOutput = 0;
extern "C" uintptr_t g_cameraFovReturn = kPacketFovCopy + sizeof kPacketFovBytes;
extern "C" uintptr_t g_gameplayCameraVtable = kGameplayCameraVtable;
// Vertical scale multiplier for the gameplay camera; 1.0 leaves the packet unchanged.
extern "C" volatile float g_cameraAspectScale = 1.0f;
extern "C" uintptr_t g_cameraAspectReturn = kPacketAspectHook + sizeof kPacketAspectBytes;

// Converts a gameplay camera angle (radians, float bits) to the panel's field of view and caches it.
extern "C" uint32_t __cdecl ScaleCameraFov(uint32_t inputBits) {
    const int percent = GetFovPercent();
    const double input = BitsFloat(inputBits);
    uint32_t outputBits = inputBits;
    if (percent != kFovDefault && input > 0.0 && input < kPi) {
        const double scaled = 2.0 * std::atan(std::tan(input / 2.0) * percent / 100.0);
        outputBits = FloatBits(static_cast<float>(scaled));
    }
    g_cameraFovOutput = outputBits;
    g_cameraFovInput = inputBits;
    return outputBits;
}

// Replaces the packet's angle copy (EDI = camera, ESI = packet). Only ZHM2CameraClass, the gameplay camera, is
// changed. A cached angle is copied with integer moves; a new angle is converted by ScaleCameraFov with the full
// x87/SSE state saved and a clean environment, like the timer stub. ECX is overwritten by the original code anyway;
// EAX, EDX, the stack and the FPU are restored, and the original code sets the flags again before reading them.
extern "C" __declspec(naked) void CameraFovStub() {
    __asm {
        mov ecx, [edi]
        cmp ecx, g_gameplayCameraVtable
        mov ecx, [edi+58h]
        jne store
        cmp ecx, g_cameraFovInput
        jne convert
        mov ecx, g_cameraFovOutput
    store:
        mov [esi+104h], ecx
        jmp dword ptr [g_cameraFovReturn]
    convert:
        push eax
        push edx
        push ebp
        mov ebp, esp
        sub esp, 528
        and esp, -16
        fxsave [esp]
        fninit
        push 1F80h
        ldmxcsr [esp]
        add esp, 4
        push ecx
        call ScaleCameraFov
        add esp, 4
        fxrstor [esp]
        mov esp, ebp
        pop ebp
        pop edx
        mov ecx, eax
        pop eax
        jmp store
    }
}

// Runs before the two instructions at 0x623b25 (EDI = camera, ESI = packet). For the gameplay camera, multiplies
// the packet's vertical scale with SSE, preserving XMM0 and never touching the x87 stack. The original code sets
// the flags again (0x623b40) before reading them.
extern "C" __declspec(naked) void CameraAspectStub() {
    __asm {
        mov ecx, [edi]
        cmp ecx, g_gameplayCameraVtable
        jne done
        cmp dword ptr [g_cameraAspectScale], 3F800000h
        je done
        sub esp, 16
        movups [esp], xmm0
        movss xmm0, dword ptr [esi+124h]
        mulss xmm0, dword ptr [g_cameraAspectScale]
        movss dword ptr [esi+124h], xmm0
        movups xmm0, [esp]
        add esp, 16
    done:
        mov ecx, [edi+6Ch]
        mov [esi+0F0h], ecx
        jmp dword ptr [g_cameraAspectReturn]
    }
}

double FovDegrees(int percent) {
    return 2.0 * std::atan(std::tan(kBaseFovXDeg * kPi / 360.0) * percent / 100.0) * 180.0 / kPi;
}

float AspectScale(unsigned width, unsigned height) {
    if (!width || !height) return 1.0f;
    // The helper treats a width of three or two heights as a triple or dual monitor and uses one screen.
    if (width / 3 >= height) width /= 3;
    if (width / 2 >= height) width /= 2;
    return static_cast<float>(4.0 / 3.0 * height / width);
}

int GetFovPercent() { return g_fovPercent.load(std::memory_order_relaxed); }

void SetFovPercent(int percent) {
    g_fovPercent.store(std::clamp(percent, kFovMin, kFovMax), std::memory_order_relaxed);
    g_cameraFovInput = kInvalidInput;  // the next gameplay packet converts its angle again
}

bool CameraFovAvailable() { return g_fovPatched.load(std::memory_order_relaxed); }

bool AspectCorrectionEnabled() { return g_correct.load(std::memory_order_relaxed); }

void SetAspectBackBuffer(unsigned width, unsigned height) {
    float scale = 1.0f;
    if (AspectCorrectionEnabled() && width && height) {
        // Same inputs as the helper: fullscreen byte [g_pSysInterface+0x5c] selects the back buffer, otherwise the
        // full-screen work area. Only read once the hash-gated patch is installed.
        const auto system = *reinterpret_cast<const uint8_t* const*>(kSysInterfaceAddress);
        const bool fullscreen = !system || system[0x5c] != 0;
        scale = fullscreen ? AspectScale(width, height)
                           : AspectScale(static_cast<unsigned>(GetSystemMetrics(SM_CXFULLSCREEN)),
                                         static_cast<unsigned>(GetSystemMetrics(SM_CYFULLSCREEN)));
    }
    if (FloatBits(g_cameraAspectScale) != FloatBits(scale)) g_cameraAspectScale = scale;
}

namespace {

bool Initialize(const FixContext& context) {
    g_correct.store(context.Enabled(L"aspect"), std::memory_order_relaxed);
    // The settings panel stores the field of view. Without the panel the original angle stays in effect.
    const int fov = context.Enabled(L"settings")
                        ? static_cast<int>(GetPrivateProfileIntW(L"settings", L"FovPercent", kFovDefault,
                                                                 context.iniPath))
                        : kFovDefault;
    SetFovPercent(fov);
    context.log("aspect: %s, field of view %d%%",
                AspectCorrectionEnabled() ? "proportion correction enabled" : "stock lens", GetFovPercent());
    return true;
}

// Same gate as the timer: the renderer's first Direct3DCreate8 call, outside the loader lock.
void OnDirect3DCreate(const FixContext& context, uintptr_t caller) {
    if (caller != kCreateReturn || InterlockedCompareExchange(&g_attempted, 1, 0) != 0) return;
    if (!IsSupportedGameExecutable()) {
        context.log("aspect: executable base or SHA-256 differs; camera patches unavailable");
        return;
    }
    if (const char* error = WriteJump(reinterpret_cast<uint8_t*>(kPacketFovCopy), kPacketFovBytes,
                                      sizeof kPacketFovBytes, reinterpret_cast<const void*>(&CameraFovStub))) {
        context.log("aspect: field of view unavailable: %s", error);
    } else {
        g_fovPatched.store(true, std::memory_order_relaxed);
        context.log("aspect: ZHM2CameraClass field of view enabled (Steam 1.0.0.175)");
    }
    if (!AspectCorrectionEnabled()) return;
    if (const char* error = WriteJump(reinterpret_cast<uint8_t*>(kPacketAspectHook), kPacketAspectBytes,
                                      sizeof kPacketAspectBytes, reinterpret_cast<const void*>(&CameraAspectStub))) {
        context.log("aspect: proportion correction unavailable: %s", error);
    } else {
        g_aspectPatched.store(true, std::memory_order_relaxed);
        context.log("aspect: ZHM2CameraClass proportion correction enabled");
    }
}

// Not a matrix change: the projection callback is where the proxy reports the current back buffer, which sets the
// engine-side scale. Every pass, including skinned meshes built from the engine's own matrix, then agrees.
bool OnProjection(d3d8::Matrix&, const d3d8::Viewport&, unsigned width, unsigned height) {
    if (g_aspectPatched.load(std::memory_order_relaxed)) SetAspectBackBuffer(width, height);
    return false;
}

}  // namespace

extern const Fix kAspectFix = {L"aspect", Initialize, nullptr, OnDirect3DCreate, nullptr, nullptr, OnProjection};

}  // namespace contracts
