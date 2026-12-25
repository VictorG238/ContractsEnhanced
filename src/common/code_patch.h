// Verified in-memory code patches for the game executable.
#pragma once

#include <windows.h>

#include <cstddef>
#include <cstdint>

namespace contracts {

// Suspends every other thread of the process for its lifetime and refuses when one of them is executing inside
// [begin, end).
class ThreadFreeze {
public:
    ThreadFreeze() = default;
    ThreadFreeze(const ThreadFreeze&) = delete;
    ThreadFreeze& operator=(const ThreadFreeze&) = delete;
    ~ThreadFreeze();

    // Returns a literal diagnostic, or null when every other thread is suspended outside the range.
    const char* SuspendOthers(uintptr_t begin, uintptr_t end);

private:
    const char* Suspend(DWORD id, uintptr_t begin, uintptr_t end);

    HANDLE threads_[256]{};
    size_t count_ = 0;
};

// Replaces `length` bytes at `site`, which must equal `expected` inside the executable image's code, with
// `replacement`. Other threads stay suspended outside the range during the write. Returns a literal diagnostic, or null
// on success.
const char* WriteCode(uint8_t* site, const uint8_t* expected, const uint8_t* replacement, size_t length);
// Same checks for a JMP rel32 to `target`, padded with NOPs to `length` (5..16).
const char* WriteJump(uint8_t* site, const uint8_t* expected, size_t length, const void* target);
// Same checks for one `call rel32` (`expected` is its five original bytes, E8 + rel32): the call then goes to `target`
// with the same arguments and return address.
const char* WriteCall(uint8_t* site, const uint8_t* expected, const void* target);
}  // namespace contracts
