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

std::atomic<int> g_fovPercent{kFovDefault};
std::atomic<uint32_t> g_gameplayM11Bits{0};
std::atomic<bool> g_correct{false};
std::atomic<bool> g_patched{false};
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

// The stub caches the last gameplay angle it converted. Output is written before input, so a reader that sees the
// new input also sees its output; SetFovPercent invalidates the input.
extern "C" volatile uint32_t g_cameraFovInput = kInvalidInput;
extern "C" volatile uint32_t g_cameraFovOutput = 0;
extern "C" uintptr_t g_cameraFovReturn = kPacketFovCopy + sizeof kPacketFovBytes;
extern "C" uintptr_t g_gameplayCameraVtable = kGameplayCameraVtable;

// Converts a gameplay camera angle (radians, float bits) to the panel's field of view and caches it.
extern "C" uint32_t __cdecl ScaleCameraFov(uint32_t inputBits) {
    const int percent = GetFovPercent();
    const double input = BitsFloat(inputBits);
    uint32_t outputBits = inputBits;
    if (percent != kFovDefault && input > 0.0 && input < kPi) {
        const double scaled = 2.0 * std::atan(std::tan(input / 2.0) * percent / 100.0);
        outputBits = FloatBits(static_cast<float>(scaled));
    }
    g_gameplayM11Bits.store(FloatBits(static_cast<float>(1.0 / std::tan(BitsFloat(outputBits) / 2.0))),
                            std::memory_order_relaxed);
    g_cameraFovOutput = outputBits;
    g_cameraFovInput = inputBits;
    return outputBits;
}

// Replaces the two copied instructions (EDI = camera, ESI = packet). Only ZHM2CameraClass, the gameplay camera, is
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

double FovDegrees(int percent) {
    return 2.0 * std::atan(std::tan(kBaseFovXDeg * kPi / 360.0) * percent / 100.0) * 180.0 / kPi;
}

float GameplayM11(int percent) {
    return static_cast<float>(1.0 / (std::tan(kBaseFovXDeg * kPi / 360.0) * percent / 100.0));
}

bool IsStockLens(const d3d8::Matrix& m, const d3d8::Viewport& viewport, unsigned width, unsigned height) {
    const auto& a = m.m;
    if (!width || !height || viewport.X != 0 || viewport.Y != 0 || viewport.Width != width ||
        viewport.Height != height)
        return false;
    if (a[2][3] != 1.0f || a[3][3] != 0.0f || !(a[0][0] > 0.0f) || !(a[1][1] > 0.0f) || a[2][0] != 0.0f ||
        a[2][1] != 0.0f || a[0][1] != 0.0f || a[1][0] != 0.0f)
        return false;
    const double ratio = double(a[1][1]) / a[0][0];
    return std::fabs(ratio - 4.0 / 3.0) < 1e-4;
}

bool CorrectGameplayProportions(d3d8::Matrix& m, const d3d8::Viewport& viewport, unsigned width, unsigned height,
                                float gameplayM11) {
    if (!IsStockLens(m, viewport, width, height) || uint64_t(width) * 3 <= uint64_t(height) * 4) return false;
    if (std::fabs(m.m[0][0] - gameplayM11) > 1e-4f * gameplayM11) return false;
    m.m[1][1] = float(double(m.m[0][0]) * width / height);
    return true;
}

int GetFovPercent() { return g_fovPercent.load(std::memory_order_relaxed); }

void SetFovPercent(int percent) {
    g_fovPercent.store(std::clamp(percent, kFovMin, kFovMax), std::memory_order_relaxed);
    g_cameraFovInput = kInvalidInput;  // the next gameplay packet converts its angle again
}

float GameplayCameraM11() { return BitsFloat(g_gameplayM11Bits.load(std::memory_order_relaxed)); }

bool CameraFovAvailable() { return g_patched.load(std::memory_order_relaxed); }

bool AspectCorrectionEnabled() { return g_correct.load(std::memory_order_relaxed); }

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
        context.log("aspect: executable base or SHA-256 differs; field of view unavailable");
        return;
    }
    if (const char* error = WriteJump(reinterpret_cast<uint8_t*>(kPacketFovCopy), kPacketFovBytes,
                                      sizeof kPacketFovBytes, reinterpret_cast<const void*>(&CameraFovStub))) {
        context.log("aspect: field of view unavailable: %s", error);
        return;
    }
    g_patched.store(true, std::memory_order_relaxed);
    context.log("aspect: ZHM2CameraClass field of view enabled (Steam 1.0.0.175)");
}

bool OnProjection(d3d8::Matrix& m, const d3d8::Viewport& viewport, unsigned width, unsigned height) {
    // Without the engine patch (another build) the default 70-degree camera is the gameplay lens.
    const float m11 = CameraFovAvailable() ? GameplayCameraM11() : GameplayM11(kFovDefault);
    return AspectCorrectionEnabled() && m11 > 0.0f && CorrectGameplayProportions(m, viewport, width, height, m11);
}

}  // namespace

extern const Fix kAspectFix = {L"aspect", Initialize, nullptr, OnDirect3DCreate, nullptr, nullptr, OnProjection};

}  // namespace contracts
