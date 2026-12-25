#pragma once

#include <cstdint>

#include "../common/d3d8_min.h"

namespace contracts {

// True for the matrix the engine builds for a scrolling texture: the identity with an offset in its third row.
bool IsTextureScroll(const d3d8::Matrix& m);

// Makes the vertex shader of the smoke cards add its texture's offset. `shader` is the engine's copy of the shader,
// before the device compiles it. Returns false, without changes, if its first instructions differ.
bool ScrollSmokeCards(uint32_t* shader);

}  // namespace contracts
