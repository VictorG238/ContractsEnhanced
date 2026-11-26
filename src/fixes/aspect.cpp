#include "aspect.h"

#include <algorithm>
#include <atomic>
#include <cmath>

#include "fix.h"

namespace contracts {
namespace {

std::atomic<int> g_fovPercent{kFovDefault};
std::atomic<bool> g_correct{false};

constexpr double kPi = 3.14159265358979323846;

}  // namespace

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

bool IsGameplayLens(const d3d8::Matrix& m, const d3d8::Viewport& viewport, unsigned width, unsigned height) {
    // cot(35 degrees): the ZCAMERA default. Main-menu cameras (45, 50, 67.4 and 18 degrees in EXP-001 logs) and
    // other authored cameras keep their framing.
    const double stockM11 = 1.0 / std::tan(kBaseFovXDeg * kPi / 360.0);
    return IsStockLens(m, viewport, width, height) && std::fabs(m.m[0][0] - stockM11) < 1e-4;
}

bool AdjustStockLens(d3d8::Matrix& m, const d3d8::Viewport& viewport, unsigned width, unsigned height, bool correct,
                     int fovPercent) {
    if (!IsGameplayLens(m, viewport, width, height)) return false;
    const bool wide = correct && uint64_t(width) * 3 > uint64_t(height) * 4;
    const bool zoom = fovPercent < kFovDefault && fovPercent >= kFovMin;
    if (!wide && !zoom) return false;
    auto& a = m.m;
    // m22 grows: the vertical angle narrows to the screen aspect while the horizontal angle stays.
    if (wide) a[1][1] = float(double(a[0][0]) * width / height);
    if (zoom) {
        const float scale = float(100.0 / fovPercent);
        a[0][0] *= scale;
        a[1][1] *= scale;
    }
    return true;
}

double FovDegrees(int percent) {
    return 2.0 * std::atan(std::tan(kBaseFovXDeg * kPi / 360.0) * percent / 100.0) * 180.0 / kPi;
}

int GetFovPercent() { return g_fovPercent.load(std::memory_order_relaxed); }

void SetFovPercent(int percent) {
    g_fovPercent.store(std::clamp(percent, kFovMin, kFovMax), std::memory_order_relaxed);
}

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

bool OnProjection(d3d8::Matrix& m, const d3d8::Viewport& viewport, unsigned width, unsigned height) {
    return AdjustStockLens(m, viewport, width, height, AspectCorrectionEnabled(), GetFovPercent());
}

}  // namespace

extern const Fix kAspectFix = {L"aspect", Initialize, nullptr, nullptr, nullptr, nullptr, OnProjection};

}  // namespace contracts
