#pragma once

#include <cstdint>

namespace contracts {

// Mean alpha of the texture HMC_C1_Metal_38a, the fence around the tree outside the asylum (mission C01-1), in 4 rows
// of 8 equal cells. The means do not depend on the texture format or resolution the player chose.
constexpr int kFenceRows = 4, kFenceColumns = 8;
constexpr uint8_t kFenceAlpha[kFenceRows][kFenceColumns] = {{179, 165, 165, 165, 165, 165, 205, 226},
                                                            {179, 84, 84, 84, 84, 130, 165, 168},
                                                            {180, 85, 85, 85, 85, 130, 165, 167},
                                                            {179, 165, 165, 165, 165, 165, 205, 226}};

bool IsFenceTexture(const uint8_t* rgba, unsigned width, unsigned height);

}  // namespace contracts
