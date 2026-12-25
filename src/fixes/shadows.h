#pragma once

#include <cstdint>

namespace contracts {

// Around the draws of the characters' outlines: the game leaves out their alpha, which tells the shadow from the rest.
void BeginOutlines(void* device);
void EndOutlines(void* device);

// Around the draws that project one character's shadow onto the surfaces around it, after the renderer has set up its
// states: each pixel is darkened once, however many layers the surface has. The end restores every state. Both do
// nothing while the game itself uses the stencil buffer.
void BeginShadow(void* device);
void EndShadow(void* device);

// Calls them from the renderer's own functions, given their first instructions: the ones that start and end the drawing
// of the outlines, and the one that sets up the states of a shadow. Returns a literal diagnostic, or null on success.
const char* PatchShadows(uint8_t* outlinesBegin, uint8_t* outlinesEnd, uint8_t* setup);

}  // namespace contracts
