// Gives the slaughterhouse (C01-2) its blue-green smoke and walls back (VD-02, VD-03a).
//
// The smoke itself is drawn right. The mission's post filter then maps the whole picture through three colour tables
// that mix every channel with a sixth of each of the others, which leaves the teal room and its smoke grey. Leaving
// out that one pass keeps the colours the OpenGL renderer shows, and the glow of the lamps and tubes, which other
// passes draw and OpenGL lacks. The tables of the other missions differ and are left alone.
#include "smoke.h"

#include "../common/d3d8_min.h"
#include "fix.h"
#include "menulight.h"

namespace contracts {

bool IsSlaughterhouseGreyMix(uint32_t red, uint32_t green, uint32_t blue) {
    constexpr uint32_t kColour = 0xffffff;
    return (red & kColour) == 0xa92a2a && (green & kColour) == 0x2aa92a && (blue & kColour) == 0x2a2aa9;
}

namespace {

constexpr DWORD kFormatArgb = 21, kLockReadOnly = 0x10;
constexpr UINT kEntries = 256;

void (*g_log)(const char*, ...) = nullptr;
bool g_reported = false;

bool Initialize(const FixContext& context) {
    g_log = context.log;
    return true;
}

// The engine's tables are managed 32-bit textures of 256x1 or 1x256 texels.
bool ReadLastEntry(void* device, DWORD stage, uint32_t& entry) {
    void* texture = nullptr;
    if (FAILED(d3d8::MethodAt<d3d8::GetTexture>(device, d3d8::kGetTexture)(device, stage, &texture)) || !texture)
        return false;
    d3d8::SurfaceDesc desc{};
    d3d8::LockedRect locked{};
    const bool read =
        d3d8::MethodAt<d3d8::GetType>(texture, d3d8::kResourceGetType)(texture) == d3d8::kResourceTexture &&
        SUCCEEDED(d3d8::MethodAt<d3d8::GetLevelDesc>(texture, d3d8::kTextureGetLevelDesc)(texture, 0, &desc)) &&
        desc.Format == kFormatArgb && desc.Pool != 0 && desc.Width * desc.Height == kEntries &&
        SUCCEEDED(d3d8::MethodAt<d3d8::LockRect>(texture, d3d8::kTextureLockRect)(texture, 0, &locked, nullptr,
                                                                                kLockReadOnly));
    if (read) {
        const auto* row = static_cast<const uint8_t*>(locked.pBits) + (desc.Height - 1) * locked.Pitch;
        entry = reinterpret_cast<const uint32_t*>(row)[desc.Width - 1];
        d3d8::MethodAt<d3d8::UnlockRect>(texture, d3d8::kTextureUnlockRect)(texture, 0);
    }
    d3d8::MethodAt<d3d8::Release>(texture, d3d8::kRelease)(texture);
    return read;
}

bool SkipPrimitive(void* device) {
    uint32_t red = 0, green = 0, blue = 0;
    if (!IsColourTablePass(device) || !ReadLastEntry(device, 1, red) || !ReadLastEntry(device, 2, green) ||
        !ReadLastEntry(device, 3, blue)) return false;
    const bool skip = IsSlaughterhouseGreyMix(red, green, blue);
    if (skip && !g_reported) {
        g_log("smoke: leaving out the slaughterhouse's grey tables");
        g_reported = true;
    }
    return skip;
}

constexpr Fix MakeFix() {
    Fix fix{L"smoke", Initialize, nullptr};
    fix.onSkipPrimitive = SkipPrimitive;
    return fix;
}

}  // namespace

extern const Fix kSmokeFix = MakeFix();

}  // namespace contracts
