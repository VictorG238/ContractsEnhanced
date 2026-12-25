#pragma once

#include <cstdint>

namespace contracts {

// Cuts the renderer's rain splashes at the surface they land on. `corners` is the code that sets the offsets of a
// splash's two lower corners from its centre, `picture` the code that sets their places in the splash's picture. Both
// change or neither does. Returns a literal diagnostic, or null on success.
const char* CutSplashes(uint8_t* corners, uint8_t* picture);

}  // namespace contracts
