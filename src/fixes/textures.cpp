// Keeps the levels' compressed textures compressed, with all their colours (VD-09).
//
// With a DisableDXT line in HitmanContracts.ini, whatever its value, the D3D renderer unpacks the levels' DXT textures
// into 16-bit ones: 16 levels per colour (A4R4G4B4) or 32 (A1R5G5B5). Layers of additive glow then show steps, as in the
// beam over the club's dance floor in C01-2. Its 32-bit fallback has no steps, but the unpacker (VA 0x631950, 0x632100)
// leaves the low bits at zero: white ends at 252 and solid alpha at 240, which darkens the club by 5%. Without the line
// the renderer passes the textures on as they are, so the fix makes it take that way.
#include "textures.h"

#include "../common/code_patch.h"
#include "../common/game_build.h"
#include "fix.h"

namespace contracts {
namespace {

constexpr uintptr_t kCreateReturn = 0x5e3823, kChoice = 0x5ef760;

volatile LONG g_attempted = 0;

// Same gate as the timer: the renderer's first Direct3DCreate8 call, outside the loader lock.
void OnDirect3DCreate(const FixContext& context, uintptr_t caller) {
    if (caller != kCreateReturn || InterlockedCompareExchange(&g_attempted, 1, 0) != 0) return;
    if (!IsSupportedGameExecutable()) {
        context.log("textures: executable base or SHA-256 differs");
        return;
    }
    if (const char* error = KeepTexturesCompressed(reinterpret_cast<uint8_t*>(kChoice)))
        context.log("textures: %s", error);
    else
        context.log("textures: compressed textures keep their colours (Steam 1.0.0.175)");
}

}  // namespace

const char* KeepTexturesCompressed(uint8_t* choice) {
    constexpr uint8_t kOriginal[] = {0x8a, 0x42, 0x6d, 0x84, 0xc0, 0x75};  // mov al, [edx+6Dh] / test al, al / jne
    constexpr uint8_t kPatched[] = {0x8a, 0x42, 0x6d, 0x30, 0xc0, 0x75};   // xor al, al: as if the option were off
    return WriteCode(choice, kOriginal, kPatched, sizeof kPatched);
}

extern const Fix kTexturesFix = {L"textures", nullptr, nullptr, OnDirect3DCreate};

}  // namespace contracts
