#include "framelimit.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdlib>
#include <cwctype>

#include "fix.h"

namespace contracts {
namespace {

constexpr int kMinFps = 15;
constexpr int kMaxFps = 1000;

std::atomic<int> g_configured{kUnlimitedFps};
int64_t g_frequency = 0;

int64_t Now() {
    LARGE_INTEGER time{};
    QueryPerformanceCounter(&time);
    return time.QuadPart;
}

int MonitorRefreshHz(HWND window) {
    MONITORINFOEXW monitor{};
    monitor.cbSize = sizeof monitor;
    if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY), &monitor)) return 0;

    DEVMODEW mode{};
    mode.dmSize = sizeof mode;
    if (!EnumDisplaySettingsW(monitor.szDevice, ENUM_CURRENT_SETTINGS, &mode)) return 0;
    return static_cast<int>(mode.dmDisplayFrequency);
}

struct Presentation {
    void* device = nullptr;
    HWND window = nullptr;
    int configured = kUnlimitedFps;
    int64_t period = 0;
    FramePacer pacer;
    HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                          TIMER_MODIFY_STATE | SYNCHRONIZE);

    ~Presentation() {
        if (timer) CloseHandle(timer);
    }
};

void WaitUntil(int64_t deadline, HANDLE timer) {
    const int64_t sleepTicks = deadline - Now() - g_frequency / 1000;
    if (sleepTicks > 0) {
        LARGE_INTEGER due{};
        due.QuadPart = -(sleepTicks * 10000000 / g_frequency);
        if (!timer || !due.QuadPart || !SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE) ||
            WaitForSingleObject(timer, INFINITE) != WAIT_OBJECT_0) {
            const auto ms = static_cast<DWORD>(sleepTicks * 1000 / g_frequency);
            if (ms) Sleep(ms);
        }
    }
    while (Now() < deadline) YieldProcessor();
}

bool Initialize(const FixContext& context) {
    LARGE_INTEGER frequency{};
    if (!QueryPerformanceFrequency(&frequency) || frequency.QuadPart < kMaxFps) {
        context.log("framelimit: performance counter unavailable");
        return false;
    }
    g_frequency = frequency.QuadPart;
    if (context.Enabled(L"framelimit")) {
        wchar_t value[32]{};
        // A missing key means the monitor refresh rate, as in the shipped INI.
        const DWORD length = GetPrivateProfileStringW(L"framelimit", L"MaxFps", L"0", value,
                                                     ARRAYSIZE(value), context.iniPath);
        SetFrameLimit(length < ARRAYSIZE(value) - 1 ? ParseMaxFps(value) : kFallbackFps);
    }
    return true;
}

void Pace(const FixContext& context, void* device, HWND window) {
    const int configured = GetFrameLimit();
    if (configured == kUnlimitedFps) return;
    thread_local Presentation presentation;
    if (presentation.device != device || presentation.window != window || presentation.configured != configured) {
        presentation.device = device;
        presentation.window = window;
        presentation.configured = configured;
        const int fps = ResolveMaxFps(configured, configured == 0 ? MonitorRefreshHz(window) : 0);
        presentation.period = g_frequency / fps;
        presentation.pacer = {};
        context.log("framelimit: %d FPS (%s, high-resolution timer %s)", fps,
                    configured == 0 ? "monitor refresh or 60 fallback" : "configured",
                    presentation.timer ? "available" : "unavailable");
    }
    const int64_t now = Now();
    const int64_t wait = presentation.pacer.Advance(now, presentation.period);
    if (wait > 0) WaitUntil(now + wait, presentation.timer);
}

}  // namespace

int ParseMaxFps(const wchar_t* value) {
    wchar_t* end = nullptr;
    errno = 0;
    const long parsed = std::wcstol(value, &end, 10);
    if (end == value || errno == ERANGE) return kFallbackFps;
    while (std::iswspace(*end)) ++end;
    if (*end || parsed < kUnlimitedFps) return kFallbackFps;
    if (parsed <= 0) return static_cast<int>(parsed);
    return static_cast<int>(std::clamp(parsed, long{kMinFps}, long{kMaxFps}));
}

int ResolveMaxFps(int configured, int monitorHz) {
    if (configured != 0) return configured;
    return monitorHz > 1 ? std::clamp(monitorHz, kMinFps, kMaxFps) : kFallbackFps;
}

int GetFrameLimit() { return g_configured.load(std::memory_order_relaxed); }

bool SetFrameLimit(int maxFps) {
    if (!g_frequency || (maxFps != kUnlimitedFps && maxFps != 0 && (maxFps < kMinFps || maxFps > kMaxFps)))
        return false;
    g_configured.store(maxFps, std::memory_order_relaxed);
    return true;
}

int64_t FramePacer::Advance(int64_t now, int64_t period) {
    if (next == 0 || now - next >= period) {
        next = now + period;
        return 0;
    }
    const int64_t wait = next > now ? next - now : 0;
    next += period;
    return wait;
}

extern const Fix kFrameLimitFix = {L"framelimit", Initialize, Pace};

}  // namespace contracts
