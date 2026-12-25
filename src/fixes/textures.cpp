// Keeps the colours of compressed textures smooth when the game does not use them compressed (VD-09).
//
// With a DisableDXT line in HitmanContracts.ini, whatever its value, the renderer unpacks the levels' DXT textures into
// 16-bit ones: 16 levels per colour (A4R4G4B4) or 32 (A1R5G5B5). Layers of additive glow then show steps, as in the
// beam over the club's dance floor in C01-2. The renderer asks Direct3D for those two formats first and has its own
// fallback to 32 bits, so it is enough to answer that they are not available.
#include "fix.h"

namespace contracts {
namespace {

constexpr DWORD kA1R5G5B5 = 25, kA4R4G4B4 = 26;

bool RefuseTextureFormat(DWORD format) { return format == kA1R5G5B5 || format == kA4R4G4B4; }

constexpr Fix MakeFix() {
    Fix fix{L"textures", nullptr, nullptr};
    fix.onRefuseTextureFormat = RefuseTextureFormat;
    return fix;
}

}  // namespace

extern const Fix kTexturesFix = MakeFix();

}  // namespace contracts
