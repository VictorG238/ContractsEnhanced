#include "timer_patch.h"

#include <windows.h>
#include <tlhelp32.h>

#include <cstring>

#include "../fixes/timer.h"

namespace contracts {
namespace {

bool ExecutableRange(const uint8_t* address, size_t length, const TimerCallSite& site) {
    MEMORY_BASIC_INFORMATION memory{};
    const DWORD type = site.image ? MEM_IMAGE : MEM_PRIVATE;
    if (!VirtualQuery(address, &memory, sizeof memory) || memory.State != MEM_COMMIT ||
        memory.AllocationBase != site.allocation || memory.Type != type)
        return false;

    const uintptr_t offset = reinterpret_cast<uintptr_t>(address) - reinterpret_cast<uintptr_t>(memory.BaseAddress);
    return offset < memory.RegionSize && length <= memory.RegionSize - offset &&
           (memory.Protect == PAGE_EXECUTE_READ || memory.Protect == PAGE_EXECUTE_READWRITE ||
            memory.Protect == PAGE_EXECUTE_WRITECOPY);
}

class ThreadFreeze {
public:
    ~ThreadFreeze() {
        for (size_t i = 0; i < count_; ++i) {
            ResumeThread(threads_[i]);
            CloseHandle(threads_[i]);
        }
    }

    const char* SuspendOthers(uintptr_t begin, uintptr_t end) {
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

private:
    const char* Suspend(DWORD id, uintptr_t begin, uintptr_t end) {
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
        if (context.Eip >= begin && context.Eip < end) return "thread is executing the timer update";
        return nullptr;
    }

    HANDLE threads_[256]{};
    size_t count_ = 0;
};

LONG ReadOperand(const uint8_t* location) {
    LONG value;
    std::memcpy(&value, location, sizeof value);
    return value;
}

}  // namespace

const char* RedirectTimerCall(const TimerCallSite& site, const void* replacement, const void*& originalTarget) {
    uint8_t* location = site.context + kTimerOperandOffset;
    if (reinterpret_cast<uintptr_t>(location) % sizeof(LONG) != 0) return "rel32 operand is misaligned";

    // The renderer is only initializing on the caller. Freeze the threads present in the snapshot
    // while checking and changing the operand, then resume them before the caller logs the result.
    ThreadFreeze freeze;
    if (const char* error = freeze.SuspendOthers(site.updateBegin, site.updateEnd)) return error;
    if (!ExecutableRange(site.context, sizeof kTimerContext, site) ||
        !ExecutableRange(site.originalTarget, sizeof kTimerFtolCode, site))
        return "timer sites are outside the executable allocation";
    if (std::memcmp(site.context, site.expected, sizeof kTimerContext) != 0)
        return "timer-call context differs";

    const uintptr_t next = reinterpret_cast<uintptr_t>(location + sizeof(LONG));
    const LONG expected = ReadOperand(site.expected + kTimerOperandOffset);
    if (site.expected[kTimerOperandOffset - 1] != 0xe8 ||
        next + static_cast<uintptr_t>(expected) != reinterpret_cast<uintptr_t>(site.originalTarget) ||
        std::memcmp(site.originalTarget, kTimerFtolCode, sizeof kTimerFtolCode) != 0)
        return "original _ftol target differs";

    const LONG redirect = static_cast<LONG>(reinterpret_cast<uintptr_t>(replacement) - next);
    const void* previous = originalTarget;
    originalTarget = site.originalTarget;

    DWORD oldProtect = 0;
    if (!VirtualProtect(location, sizeof(LONG), PAGE_EXECUTE_READWRITE, &oldProtect)) {
        originalTarget = previous;
        return "could not make the rel32 writable";
    }

    auto* operand = reinterpret_cast<volatile LONG*>(location);
    const bool exchanged = InterlockedCompareExchange(operand, redirect, expected) == expected;
    const bool flushed = !exchanged || FlushInstructionCache(GetCurrentProcess(), location - 1, 5);
    const bool verified = exchanged && *operand == redirect;
    DWORD ignored = 0;
    if (!exchanged || (flushed && verified)) {
        if (VirtualProtect(location, sizeof(LONG), oldProtect, &ignored)) {
            if (!exchanged) originalTarget = previous;
            return exchanged ? nullptr : "rel32 changed before the exchange";
        }
    }

    const bool rolledBack = !exchanged ||
        (InterlockedCompareExchange(operand, expected, redirect) == redirect && *operand == expected);
    const bool rollbackFlushed = !exchanged || FlushInstructionCache(GetCurrentProcess(), location - 1, 5);
    const bool restored = VirtualProtect(location, sizeof(LONG), oldProtect, &ignored) != FALSE;
    if (rolledBack && rollbackFlushed) originalTarget = previous;
    return rolledBack && rollbackFlushed && restored
        ? "rel32 write or protection check failed; rolled back"
        : "rel32 rollback or protection restoration could not be verified";
}

}  // namespace contracts
