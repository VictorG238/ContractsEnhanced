#pragma once

#include "../common/d3d8_min.h"

namespace contracts {

// True for the matrix the engine builds for a scrolling texture: the identity with an offset in its third row.
bool IsTextureScroll(const d3d8::Matrix& m);

}  // namespace contracts
