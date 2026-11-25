#pragma once

#include <cstdint>

namespace contracts {

constexpr int kFallbackFps = 60;
constexpr int kUnlimitedFps = -1;

int ParseMaxFps(const wchar_t* value);
int ResolveMaxFps(int configured, int monitorHz);
int GetFrameLimit();
bool SetFrameLimit(int maxFps);

// Keep the previous deadline to absorb small overshoots, restarting after a missed full period.
struct FramePacer {
    int64_t next = 0;
    int64_t Advance(int64_t now, int64_t period);
};

}  // namespace contracts
