// Cuts the rain's splashes at the surface they land on (VD-04).
//
// The D3D renderer draws each splash as an upright picture centred on a random point of the ground (VA 0x5d9a90), so its
// lower half lies below the surface. Solid ground hides that half. Water does not: it is drawn later and leaves no
// depth, so a river shows whole balls instead of splashes. Without the lower half both look the same.
// The OpenGL renderer has no splashes at all: its version of the routine (0x6bd110) is empty.
#include "splash.h"

#include <cstring>

#include "../common/code_patch.h"
#include "../common/game_build.h"
#include "fix.h"

namespace contracts {
namespace {

constexpr uintptr_t kCreateReturn = 0x5e3823;
constexpr uintptr_t kCorners = 0x5d9be9, kPicture = 0x5d9ecd;

// mov [esp+0E0h], -0.5 / mov [esp+0E4h], ebx (0) / mov [esp+0E8h], 0.5 / mov [esp+0ECh], -0.5: the lower corners' y, on
// both sides of the first one's z and the second one's x.
constexpr uint8_t kCornerCode[] = {0xc7, 0x84, 0x24, 0xe0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xbf, 0x89, 0x9c, 0x24,
                                   0xe4, 0x00, 0x00, 0x00, 0xc7, 0x84, 0x24, 0xe8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                   0x3f, 0xc7, 0x84, 0x24, 0xec, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xbf};
// mov [esp+1B4h], 0 / mov [esp+1B8h], 1.0 / mov [esp+1BCh], 0: the lower corners' v, around the second one's u.
constexpr uint8_t kPictureCode[] = {0xc7, 0x84, 0x24, 0xb4, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                    0xc7, 0x84, 0x24, 0xb8, 0x01, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3f,
                                    0xc7, 0x84, 0x24, 0xbc, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
// High byte of the two floats in each piece.
constexpr size_t kCornerY[] = {10, 39}, kPictureV[] = {10, 32};

volatile LONG g_attempted = 0;

// Same gate as the timer: the renderer's first Direct3DCreate8 call, outside the loader lock.
void OnDirect3DCreate(const FixContext& context, uintptr_t caller) {
    if (caller != kCreateReturn || InterlockedCompareExchange(&g_attempted, 1, 0) != 0) return;
    if (!IsSupportedGameExecutable()) {
        context.log("splash: executable base or SHA-256 differs");
        return;
    }
    if (const char* error = CutSplashes(reinterpret_cast<uint8_t*>(kCorners), reinterpret_cast<uint8_t*>(kPicture)))
        context.log("splash: %s", error);
    else
        context.log("splash: rain splashes end at the surface (Steam 1.0.0.175)");
}

}  // namespace

const char* CutSplashes(uint8_t* corners, uint8_t* picture) {
    uint8_t cutCorners[sizeof kCornerCode], cutPicture[sizeof kPictureCode];
    std::memcpy(cutCorners, kCornerCode, sizeof cutCorners);
    std::memcpy(cutPicture, kPictureCode, sizeof cutPicture);
    for (const size_t i : kCornerY) cutCorners[i] = 0x00;   // -0.5 -> 0: from the bottom to the centre
    for (const size_t i : kPictureV) cutPicture[i] = 0x3f;  // 0 -> 0.5: the same place in the picture
    if (const char* error = WriteCode(corners, kCornerCode, cutCorners, sizeof cutCorners)) return error;
    const char* error = WriteCode(picture, kPictureCode, cutPicture, sizeof cutPicture);
    // One without the other would squeeze the whole picture into the upper half.
    if (error && WriteCode(corners, cutCorners, kCornerCode, sizeof cutCorners)) return "half patched";
    return error;
}

extern const Fix kSplashFix = {L"splash", nullptr, nullptr, OnDirect3DCreate};

}  // namespace contracts
