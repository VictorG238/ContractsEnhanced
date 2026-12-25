#pragma once

namespace contracts {

// Height of the post filter's blur buffers at 640x480, the resolution its light beams and glow were made for.
constexpr unsigned kGlowHeight = 240;

// The renderer blurs in buffers of exactly half the back buffer. Returns true and sets the size to kGlowHeight lines in
// the screen's proportions for such a buffer, if it is larger than that.
bool GlowBufferSize(unsigned& width, unsigned& height, unsigned screenWidth, unsigned screenHeight);

}  // namespace contracts
