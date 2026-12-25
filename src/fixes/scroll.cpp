// Moves scrolling textures, such as the rain running down the main menu's window (VD-01b).
//
// A level's ScrollTexture object gives a texture a speed. The engine's D3D material setup (VA 0x5e9d20) turns it into
// an offset and submits it as the stage 0 texture matrix, but never sets D3DTSS_TEXTURETRANSFORMFLAGS, so Direct3D
// ignores the matrix. The OpenGL renderer (0x5f9200) loads the same offset and needs no switch.
#include "scroll.h"

#include "fix.h"

namespace contracts {

bool IsTextureScroll(const d3d8::Matrix& m) {
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column)
            if ((row != 2 || column > 1) && m.m[row][column] != (row == column ? 1.0f : 0.0f)) return false;
    return m.m[2][0] != 0.0f || m.m[2][1] != 0.0f;
}

namespace {

constexpr DWORD kTextureTransformFlags = 24, kDisable = 0, kCount2 = 2;

void (*g_log)(const char*, ...) = nullptr;
bool g_reported = false;
// The texture the current scroll matrix belongs to, or null. Only compared, never used as an object.
const void* g_scrolled = nullptr;

const void* BoundTexture(void* device) {
    void* texture = nullptr;
    if (FAILED(d3d8::MethodAt<d3d8::GetTexture>(device, d3d8::kGetTexture)(device, 0, &texture)) || !texture)
        return nullptr;
    d3d8::MethodAt<d3d8::Release>(texture, d3d8::kRelease)(texture);
    return texture;
}

bool Initialize(const FixContext& context) {
    g_log = context.log;
    return true;
}

// The engine binds the texture before it submits the matrix.
void OnTextureTransform(void* device, const d3d8::Matrix& m) {
    g_scrolled = IsTextureScroll(m) ? BoundTexture(device) : nullptr;
}

bool BeforeIndexedDraw(void* device) {
    DWORD flags = kDisable;
    if (!g_scrolled || g_scrolled != BoundTexture(device) ||
        FAILED(d3d8::MethodAt<d3d8::GetTextureStageState>(device, d3d8::kGetTextureStageState)(
            device, 0, kTextureTransformFlags, &flags)) || flags != kDisable ||
        FAILED(d3d8::MethodAt<d3d8::SetTextureStageState>(device, d3d8::kSetTextureStageState)(
            device, 0, kTextureTransformFlags, kCount2))) return false;
    if (!g_reported) g_log("scroll: moving the first scrolling texture");
    g_reported = true;
    return true;
}

void AfterIndexedDraw(void* device) {
    d3d8::MethodAt<d3d8::SetTextureStageState>(device, d3d8::kSetTextureStageState)(device, 0, kTextureTransformFlags,
                                                                                   kDisable);
}

constexpr Fix MakeFix() {
    Fix fix{L"scroll", Initialize, nullptr};
    fix.onTextureTransform = OnTextureTransform;
    fix.onBeforeIndexedDraw = BeforeIndexedDraw;
    fix.onAfterIndexedDraw = AfterIndexedDraw;
    return fix;
}

}  // namespace

extern const Fix kScrollFix = MakeFix();

}  // namespace contracts
