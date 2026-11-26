#include "game_ini.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

namespace contracts {
namespace {

// [begin, end) of a line without its terminator; `next` starts the following line.
struct LineSpan {
    size_t begin, end, next;
};

std::vector<LineSpan> Lines(const std::string& text) {
    std::vector<LineSpan> lines;
    size_t i = 0;
    while (i < text.size()) {
        size_t end = text.find('\n', i);
        const size_t next = end == std::string::npos ? text.size() : end + 1;
        if (end == std::string::npos) end = text.size();
        if (end > i && text[end - 1] == '\r') --end;
        lines.push_back({i, end, next});
        i = next;
    }
    return lines;
}

bool KeyMatches(const std::string& text, const LineSpan& line, const char* key, size_t* valueBegin) {
    size_t p = line.begin;
    while (p < line.end && (text[p] == ' ' || text[p] == '\t')) ++p;
    const size_t start = p;
    while (p < line.end && text[p] != ' ' && text[p] != '\t' && text[p] != '=') ++p;
    const size_t length = std::strlen(key);
    if (p - start != length) return false;
    for (size_t i = 0; i < length; ++i) {
        if (std::tolower(static_cast<unsigned char>(text[start + i])) !=
            std::tolower(static_cast<unsigned char>(key[i])))
            return false;
    }
    while (p < line.end && (text[p] == ' ' || text[p] == '\t' || text[p] == '=')) ++p;
    *valueBegin = p;
    return true;
}

}  // namespace

bool ParseResolution(const std::string& text, Resolution* out) {
    unsigned width = 0, height = 0;
    char separator = 0;
    if (sscanf_s(text.c_str(), " %u %c %u", &width, &separator, 1u, &height) != 3 ||
        (separator != 'x' && separator != 'X') || width < 640 || height < 480 || width > 16384 || height > 16384)
        return false;
    out->width = width;
    out->height = height;
    return true;
}

std::vector<Resolution> ResolutionChoices(std::vector<Resolution> modes, Resolution current) {
    modes.erase(std::remove_if(modes.begin(), modes.end(),
                               [](const Resolution& mode) { return mode.width < 640 || mode.height < 480; }),
                modes.end());
    if (current.width >= 640 && current.height >= 480) modes.push_back(current);
    std::sort(modes.begin(), modes.end());
    modes.erase(std::unique(modes.begin(), modes.end()), modes.end());
    return modes;
}

bool FindIniLine(const std::string& text, const char* key, std::string* value) {
    for (const LineSpan& line : Lines(text)) {
        size_t begin = 0;
        if (!KeyMatches(text, line, key, &begin)) continue;
        if (value) {
            size_t end = line.end;
            while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t')) --end;
            value->assign(text, begin, end - begin);
        }
        return true;
    }
    return false;
}

std::string SetIniLine(const std::string& text, const char* key, const std::string& value, bool remove) {
    const bool lfOnly = text.find('\n') != std::string::npos && text.find("\r\n") == std::string::npos;
    const std::string eol = lfOnly ? "\n" : "\r\n";
    const std::string replacement = value.empty() ? std::string(key) : std::string(key) + " " + value;
    std::string out;
    bool written = false;
    for (const LineSpan& line : Lines(text)) {
        size_t begin = 0;
        if (KeyMatches(text, line, key, &begin)) {
            if (!remove && !written) {
                out += replacement;
                out.append(text, line.end, line.next - line.end);
            }
            written = true;
            continue;
        }
        out.append(text, line.begin, line.next - line.begin);
    }
    if (!remove && !written) {
        if (!out.empty() && out.back() != '\n') out += eol;
        out += replacement + eol;
    }
    return out;
}

}  // namespace contracts
