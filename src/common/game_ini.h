// HitmanContracts.ini helpers. The file is "Key Value" per line; some lines use "Key=Value" and flags such as
// `Window` are a bare key. Keys match case-insensitively on the first token (up to space, tab or '=').
#pragma once

#include <string>
#include <vector>

namespace contracts {

struct Resolution {
    unsigned width = 0, height = 0;
    bool operator==(const Resolution& other) const { return width == other.width && height == other.height; }
    bool operator<(const Resolution& other) const {
        return width != other.width ? width < other.width : height < other.height;
    }
};

// Parses "1920x1080" (spaces allowed around x). False if malformed, below 640x480 or above 16384.
bool ParseResolution(const std::string& text, Resolution* out);
// Sorted unique `modes` of at least 640x480, with `current` added when valid.
std::vector<Resolution> ResolutionChoices(std::vector<Resolution> modes, Resolution current);

bool FindIniLine(const std::string& text, const char* key, std::string* value);
// Replaces the first line of `key` with "Key Value" (bare "Key" when `value` is empty) and drops its duplicates, or
// removes every line of `key` when `remove`. A missing key is appended. Existing line endings are kept.
std::string SetIniLine(const std::string& text, const char* key, const std::string& value, bool remove = false);

}  // namespace contracts
