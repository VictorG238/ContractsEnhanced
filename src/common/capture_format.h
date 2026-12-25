// Formatting and image helpers for the D3D8 frame capture diagnostic. Pure functions, no device access.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace capture {

// D3D8 render states and texture stage states the capture records, in enum order.
struct StateInfo {
    uint32_t id;
    const char* name;
    // How the value is printed: blend factor, comparison, float bits, texture op, argument, ...
    enum Kind : uint8_t { Number, Hex, Bool, Float, Blend, Cmp, Cull, Fog, Op, Arg, Filter, Address, Stencil,
                          BlendOp, TexCoord } kind;
};

// Upper bound on either table's length, for fixed-size value buffers.
constexpr size_t kMaxStates = 96;

extern const StateInfo kRenderStates[];
extern const size_t kRenderStateCount;
extern const StateInfo kStageStates[];
extern const size_t kStageStateCount;

// "SRCALPHA", "LESSEQUAL", "1.500000", "TEXTURE|COMPLEMENT", ...
std::string FormatValue(StateInfo::Kind kind, uint32_t value);
// "DXT1", "A8R8G8B8", or the number for formats without a name.
std::string FormatName(uint32_t format);
// "TRILIST", "STRIP", ...
const char* PrimitiveName(uint32_t type);
// "XYZ|NORMAL|DIFFUSE|TEX2" for a fixed-function vertex format handle.
std::string FvfName(uint32_t fvf);
// Byte offset of the diffuse colour in a fixed-function vertex, or -1 without one.
int DiffuseOffset(uint32_t fvf);

// Appends " NAME=value" for every state whose value differs between `previous` and `current` (both indexed like
// `states`). `known` marks entries of `current` that were read successfully; unknown ones are skipped.
void AppendChanges(std::string& line, const StateInfo* states, size_t count, const uint32_t* previous,
                   const uint32_t* current, const bool* known, bool all);

// Converts `height` rows of `format` pixels (`pitch` bytes apart; DXT rows are 4-pixel block rows) to RGBA8.
// Returns false for formats it does not decode. V8U8 maps signed U and V to red and green around 128.
bool DecodeToRgba(uint32_t format, const uint8_t* data, size_t pitch, unsigned width, unsigned height,
                  std::vector<uint8_t>& rgba);

// Uncompressed (stored deflate) RGBA8 PNG.
std::vector<uint8_t> EncodePng(const uint8_t* rgba, unsigned width, unsigned height);

}  // namespace capture
