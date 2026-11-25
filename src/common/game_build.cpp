#include "game_build.h"

#include <windows.h>
#include <bcrypt.h>

#include <cstdint>
#include <cstring>

namespace contracts {
namespace {

bool VerifyGameExecutable() {
    constexpr uintptr_t imageBase = 0x400000;
    constexpr LONGLONG executableSize = 3756135;
    constexpr uint8_t expectedHash[] = {
        0x18, 0x9f, 0x8c, 0xe2, 0xe4, 0x06, 0x03, 0xdb, 0x13, 0x87, 0x26, 0x6e, 0x96, 0x0f, 0xcf, 0x10,
        0x2c, 0x47, 0x9a, 0xd4, 0xde, 0x83, 0xd3, 0x1b, 0x1c, 0xbf, 0xe3, 0x64, 0x7b, 0x6c, 0xd7, 0x02,
    };
    HMODULE image = GetModuleHandleW(nullptr);
    if (reinterpret_cast<uintptr_t>(image) != imageBase) return false;
    wchar_t path[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(image, path, ARRAYSIZE(path));
    if (!length || length >= ARRAYSIZE(path)) return false;
    const HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                    FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;

    LARGE_INTEGER size{};
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    bool valid = GetFileSizeEx(file, &size) && size.QuadPart == executableSize &&
        BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0 &&
        BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0) >= 0;
    uint8_t chunk[16 * 1024];
    while (valid) {
        DWORD count = 0;
        valid = ReadFile(file, chunk, sizeof chunk, &count, nullptr) != FALSE;
        if (!valid || !count) break;
        valid = BCryptHashData(hash, chunk, count, 0) >= 0;
    }
    uint8_t digest[sizeof expectedHash]{};
    valid = valid && BCryptFinishHash(hash, digest, sizeof digest, 0) >= 0 &&
        std::memcmp(digest, expectedHash, sizeof digest) == 0;
    if (hash) BCryptDestroyHash(hash);
    if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
    CloseHandle(file);
    return valid;
}

}  // namespace

bool IsSupportedGameExecutable() {
    static const bool supported = VerifyGameExecutable();
    return supported;
}

}  // namespace contracts
