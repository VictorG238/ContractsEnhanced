#pragma once

#include <cstdint>

namespace contracts {

// True for the colour tables that turn the slaughterhouse (C01-2) half grey, given the last entry of the red, green
// and blue table (XRGB).
bool IsSlaughterhouseGreyMix(uint32_t red, uint32_t green, uint32_t blue);

}  // namespace contracts
