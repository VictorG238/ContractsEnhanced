#pragma once

#include <cstdint>
#include <windows.h>

namespace contracts {

struct FixContext {
    const wchar_t* iniPath;
    void (*log)(const char*, ...);

    int ReadDigit(const wchar_t* section, const wchar_t* key, int maximum, int fallback) const {
        wchar_t value[3]{};
        const DWORD length = GetPrivateProfileStringW(section, key, L"", value, ARRAYSIZE(value), iniPath);
        const int parsed = value[0] - L'0';
        return length == 1 && parsed >= 0 && parsed <= maximum ? parsed : fallback;
    }

    bool Enabled(const wchar_t* section) const { return ReadDigit(section, L"Enabled", 1, 0) == 1; }
};

struct Fix {
    const wchar_t* id;
    bool (*initialize)(const FixContext& context);
    void (*onPresent)(const FixContext& context, void* device, HWND window);
    void (*onDirect3DCreate)(const FixContext& context, uintptr_t caller) = nullptr;
    void (*onBeforePresent)(const FixContext&, void* device, HWND window, unsigned width, unsigned height) = nullptr;
    void (*onBeforeReset)(void* device) = nullptr;
};

extern const Fix* const kFixes[];
extern const size_t kFixCount;

}  // namespace contracts
