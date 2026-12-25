// Draws both sides of the fence around the tree outside the asylum, mission C01-1 (VD-08).
//
// The engine culls back faces unless the material carries its "twosided" flag (0x80000, applied at VA 0x5e7c99 for
// Direct3D and 0x5f910e for OpenGL). The fence is a single layer of faces without that flag, so its far half vanishes.
// Other see-through surfaces must keep their culling: the manor windows, for one, have a second grid on the outside
// that would cover the view (EXP-007).
#include "twosided.h"

#include <cstdlib>
#include <vector>

#include "../common/capture_format.h"
#include "fix.h"

namespace contracts {

bool IsFenceTexture(const uint8_t* rgba, unsigned width, unsigned height) {
    // Where the game unpacks its textures to 32 bits, alpha ends at 240 instead of 255, which moves the fence's cells
    // by up to 14. The nearest other texture of the game differs by 76 in some cell.
    constexpr int kTolerance = 24;
    if (!height || width != 2 * height || width % kFenceColumns || height % kFenceRows) return false;
    const unsigned cellWidth = width / kFenceColumns, cellHeight = height / kFenceRows;
    for (unsigned row = 0; row < kFenceRows; ++row)
        for (unsigned column = 0; column < kFenceColumns; ++column) {
            unsigned sum = 0;
            for (unsigned y = row * cellHeight; y < (row + 1) * cellHeight; ++y)
                for (unsigned x = column * cellWidth; x < (column + 1) * cellWidth; ++x)
                    sum += rgba[(y * width + x) * 4 + 3];
            const int mean = static_cast<int>(sum / (cellWidth * cellHeight));
            if (std::abs(mean - kFenceAlpha[row][column]) > kTolerance) return false;
        }
    return true;
}

namespace {

// Direct3D 8 render states and values.
constexpr DWORD kAlphaTestEnable = 15, kCullMode = 22, kAlphaRef = 24, kAlphaFunc = 25, kAlphaBlendEnable = 27;
constexpr DWORD kCullNone = 1, kCmpGreater = 5;
constexpr DWORD kLockReadOnly = 0x10;
// Texels below this alpha add nothing visible. Rejecting them keeps the holes out of the depth buffer, which would
// otherwise hide the far half behind the near one.
constexpr DWORD kHoleAlpha = 8;

// The verdict is stored on the texture itself, so it dies with it and a reused address starts clean.
constexpr GUID kVerdictId = {0x6b1f3c52, 0x8d0e, 0x4e57, {0x9a, 0x41, 0x2c, 0x77, 0xe0, 0x5b, 0x1d, 0x93}};

void (*g_log)(const char*, ...) = nullptr;

struct Saved {
    DWORD state, value;
};
Saved g_saved[4]{};
unsigned g_savedCount = 0;

// 0 when the state cannot be read (pure device). The cull mode is never 0, so the fix then leaves every draw alone.
DWORD GetState(void* device, DWORD state) {
    DWORD value = 0;
    return SUCCEEDED(d3d8::MethodAt<d3d8::GetRenderState>(device, d3d8::kGetRenderState)(device, state, &value))
               ? value : 0;
}

void Override(void* device, DWORD state, DWORD value) {
    const DWORD previous = GetState(device, state);
    if (previous != value &&
        SUCCEEDED(d3d8::MethodAt<d3d8::SetRenderState>(device, d3d8::kSetRenderState)(device, state, value)))
        g_saved[g_savedCount++] = {state, previous};
}

bool ReadVerdict(void* texture) {
    if (d3d8::MethodAt<d3d8::GetType>(texture, d3d8::kResourceGetType)(texture) != d3d8::kResourceTexture)
        return false;
    d3d8::SurfaceDesc desc{};
    d3d8::LockedRect locked{};
    if (FAILED(d3d8::MethodAt<d3d8::GetLevelDesc>(texture, d3d8::kTextureGetLevelDesc)(texture, 0, &desc)) ||
        desc.Pool == 0 ||  // default-pool textures cannot be read
        FAILED(d3d8::MethodAt<d3d8::LockRect>(texture, d3d8::kTextureLockRect)(texture, 0, &locked, nullptr,
                                                                              kLockReadOnly))) return false;
    std::vector<uint8_t> rgba;
    const bool fence = locked.pBits && locked.Pitch > 0 &&
                       capture::DecodeToRgba(desc.Format, static_cast<const uint8_t*>(locked.pBits),
                                             static_cast<size_t>(locked.Pitch), desc.Width, desc.Height, rgba) &&
                       IsFenceTexture(rgba.data(), desc.Width, desc.Height);
    d3d8::MethodAt<d3d8::UnlockRect>(texture, d3d8::kTextureUnlockRect)(texture, 0);
    if (fence)
        g_log("twosided: fence texture found (%ux%u %s)", desc.Width, desc.Height,
              capture::FormatName(desc.Format).c_str());
    return fence;
}

bool HasFenceTexture(void* device) {
    void* texture = nullptr;
    if (FAILED(d3d8::MethodAt<d3d8::GetTexture>(device, d3d8::kGetTexture)(device, 0, &texture)) || !texture)
        return false;
    BYTE fence = 0;
    DWORD size = sizeof fence;
    if (FAILED(d3d8::MethodAt<d3d8::GetPrivateData>(texture, d3d8::kResourceGetPrivateData)(texture, kVerdictId,
                                                                                           &fence, &size))) {
        fence = ReadVerdict(texture);
        d3d8::MethodAt<d3d8::SetPrivateData>(texture, d3d8::kResourceSetPrivateData)(texture, kVerdictId, &fence,
                                                                                    sizeof fence, 0);
    }
    d3d8::MethodAt<d3d8::Release>(texture, d3d8::kRelease)(texture);
    return fence != 0;
}

bool Initialize(const FixContext& context) {
    g_log = context.log;
    return true;
}

bool BeforeIndexedDraw(void* device, UINT, UINT) {
    if (GetState(device, kCullMode) <= kCullNone || !GetState(device, kAlphaBlendEnable) || !HasFenceTexture(device))
        return false;
    g_savedCount = 0;
    if (!GetState(device, kAlphaTestEnable)) {
        Override(device, kAlphaRef, kHoleAlpha);
        Override(device, kAlphaFunc, kCmpGreater);
        Override(device, kAlphaTestEnable, TRUE);
    }
    Override(device, kCullMode, kCullNone);
    return true;
}

// The engine caches the states it set, so every one goes back to its value.
void AfterIndexedDraw(void* device) {
    while (g_savedCount) {
        const Saved& saved = g_saved[--g_savedCount];
        d3d8::MethodAt<d3d8::SetRenderState>(device, d3d8::kSetRenderState)(device, saved.state, saved.value);
    }
}

}  // namespace

extern const Fix kTwoSidedFix = {L"twosided", Initialize, nullptr, nullptr, nullptr, nullptr,
                                 nullptr,     nullptr,    nullptr, BeforeIndexedDraw, AfterIndexedDraw};

}  // namespace contracts
