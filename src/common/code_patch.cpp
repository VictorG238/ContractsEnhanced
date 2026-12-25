#include "code_patch.h"

#include <tlhelp32.h>

#include <cstring>

namespace contracts {

ThreadFreeze::~ThreadFreeze() {
    for (size_t i = 0; i < count_; ++i) {
        ResumeThread(threads_[i]);
        CloseHandle(threads_[i]);
    }
}

const char* ThreadFreeze::SuspendOthers(uintptr_t begin, uintptr_t end) {
    const DWORD pid = GetCurrentProcessId();
    const DWORD self = GetCurrentThreadId();
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return "thread snapshot failed";

    const char* error = nullptr;
    THREADENTRY32 thread{};
    thread.dwSize = sizeof thread;
    if (!Thread32First(snapshot, &thread)) error = "thread enumeration failed";
    while (!error) {
        if (thread.th32OwnerProcessID == pid && thread.th32ThreadID != self)
            error = Suspend(thread.th32ThreadID, begin, end);
        if (error) break;
        thread.dwSize = sizeof thread;
        if (!Thread32Next(snapshot, &thread)) {
            if (GetLastError() != ERROR_NO_MORE_FILES) error = "thread enumeration failed";
            break;
        }
    }
    CloseHandle(snapshot);
    return error;
}

const char* ThreadFreeze::Suspend(DWORD id, uintptr_t begin, uintptr_t end) {
    if (count_ == ARRAYSIZE(threads_)) return "too many threads to suspend";
    HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, id);
    if (!thread) return "could not open a thread";
    if (SuspendThread(thread) == static_cast<DWORD>(-1)) {
        CloseHandle(thread);
        return "could not suspend a thread";
    }
    threads_[count_++] = thread;
    CONTEXT context{};
    context.ContextFlags = CONTEXT_CONTROL;
    if (!GetThreadContext(thread, &context)) return "could not inspect a suspended thread";
    if (context.Eip >= begin && context.Eip < end) return "a thread is executing the patch site";
    return nullptr;
}

const char* WriteCode(uint8_t* site, const uint8_t* expected, const uint8_t* replacement, size_t length) {
    const auto begin = reinterpret_cast<uintptr_t>(site);

    MEMORY_BASIC_INFORMATION memory{};
    if (!VirtualQuery(site, &memory, sizeof memory) || memory.State != MEM_COMMIT || memory.Type != MEM_IMAGE ||
        memory.AllocationBase != GetModuleHandleW(nullptr) ||
        begin + length > reinterpret_cast<uintptr_t>(memory.BaseAddress) + memory.RegionSize ||
        !(memory.Protect == PAGE_EXECUTE_READ || memory.Protect == PAGE_EXECUTE_READWRITE ||
          memory.Protect == PAGE_EXECUTE_WRITECOPY))
        return "patch site is outside the executable code";

    ThreadFreeze freeze;
    if (const char* error = freeze.SuspendOthers(begin, begin + length)) return error;
    if (std::memcmp(site, expected, length) != 0) return "original bytes differ";
    DWORD oldProtect = 0;
    if (!VirtualProtect(site, length, PAGE_EXECUTE_READWRITE, &oldProtect)) return "could not make the code writable";
    std::memcpy(site, replacement, length);
    const bool written = std::memcmp(site, replacement, length) == 0;
    if (!written) std::memcpy(site, expected, length);
    FlushInstructionCache(GetCurrentProcess(), site, length);
    DWORD ignored = 0;
    const bool restored = VirtualProtect(site, length, oldProtect, &ignored) != FALSE;
    if (!written) return "patch write could not be verified; restored";
    return restored ? nullptr : "patched, but the code protection could not be restored";
}

namespace {
// `opcode` rel32 to `target` at `site`, padded with NOPs to `length`; see WriteJump.
const char* WriteBranch(uint8_t* site, const uint8_t* expected, size_t length, const void* target, uint8_t opcode) {
    constexpr size_t kJump = 5;
    if (length < kJump || length > 16) return "unsupported patch length";
    uint8_t replacement[16];
    replacement[0] = opcode;
    const auto relative = static_cast<int32_t>(reinterpret_cast<uintptr_t>(target) -
                                               (reinterpret_cast<uintptr_t>(site) + kJump));
    std::memcpy(replacement + 1, &relative, sizeof relative);
    std::memset(replacement + kJump, 0x90, length - kJump);
    return WriteCode(site, expected, replacement, length);
}
}  // namespace

const char* WriteJump(uint8_t* site, const uint8_t* expected, size_t length, const void* target) {
    return WriteBranch(site, expected, length, target, 0xe9);
}

const char* WriteCall(uint8_t* site, const uint8_t* expected, const void* target) {
    if (expected[0] != 0xe8) return "expected bytes are not a call rel32";
    return WriteBranch(site, expected, 5, target, 0xe8);
}
}  // namespace contracts
