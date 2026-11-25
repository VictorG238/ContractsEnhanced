#pragma once

#include <cstdint>

namespace contracts {

struct TimerCallSite {
    uint8_t* context;
    const uint8_t* expected;
    const uint8_t* originalTarget;
    const void* allocation;
    uintptr_t updateBegin;
    uintptr_t updateEnd;
    bool image;
};

// Returns a literal diagnostic after resuming all suspended threads.
// A null result means the aligned rel32 operand was redirected successfully.
const char* RedirectTimerCall(const TimerCallSite& site, const void* replacement, const void*& originalTarget);
const char* InstallTimerRedirect(const TimerCallSite& site);

}  // namespace contracts
