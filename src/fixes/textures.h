#pragma once

#include <cstdint>

namespace contracts {

// Makes the Direct3D renderer hand its compressed textures to the graphics card as they are, whatever the game's
// DisableDXT option says. `choice` is the code that reads the option for a DXT3 texture; DXT1 joins it at the test.
// Returns a literal diagnostic, or null on success.
const char* KeepTexturesCompressed(uint8_t* choice);

}  // namespace contracts
