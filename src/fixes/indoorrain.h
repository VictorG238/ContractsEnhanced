#pragma once

#include <cstdint>

namespace contracts {

// Makes the renderer's rain respect the clip planes the game passes with it. `choice` is the instruction that reads
// whether the rain may use the vertex shader. Returns a literal diagnostic, or null on success.
const char* ClipRain(uint8_t* choice);

}  // namespace contracts
