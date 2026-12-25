// Moves scrolling textures, such as the rain running down the main menu's window (VD-01b).
//
// A level's ScrollTexture object gives a texture a speed. The engine's D3D material setup (VA 0x5e9d20) turns it into
// an offset and submits it as the stage 0 texture matrix, but never sets D3DTSS_TEXTURETRANSFORMFLAGS, so Direct3D
// ignores the matrix. The OpenGL renderer (0x5f9200) loads the same offset and needs no switch.
//
// Smoke cards, such as the ones over the lamps beside the club's dance floor in C01-2, go through a vertex shader
// (0x77ac50), which the switch does not reach (VD-12). The engine hands it the same matrix (0x5d45ea), with the offset
// in the row for a third coordinate of 1. In a shader that coordinate is 0 and the fourth is 1, so the smoke is still.
#include "scroll.h"

#include <cmath>
#include <cstring>

#include "../common/game_build.h"
#include "fix.h"

namespace contracts {

bool IsTextureScroll(const d3d8::Matrix& m) {
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column)
            if ((row != 2 || column > 1) && m.m[row][column] != (row == column ? 1.0f : 0.0f)) return false;
    return m.m[2][0] != 0.0f || m.m[2][1] != 0.0f;
}

bool ScrollSmokeCards(uint32_t* shader) {
    constexpr uint32_t kCoordinate = 0x90e40003, kCoordinateWithOffset = 0x90f40003;  // v3, v3.xyww
    // vs.1.1 / dp4 oT0.x, c5, v3 / dp4 oT0.y, c6, v3
    constexpr uint32_t kOriginal[] = {0xfffe0101, 0x9,        0xe0010000, 0xa0e40005, kCoordinate,
                                      0x9,        0xe0020000, 0xa0e40006, kCoordinate};
    if (std::memcmp(shader, kOriginal, sizeof kOriginal) != 0) return false;
    shader[4] = shader[8] = kCoordinateWithOffset;
    return true;
}

namespace {

constexpr DWORD kTextureTransformFlags = 24, kDisable = 0, kCount2 = 2;
constexpr uintptr_t kCreateReturn = 0x5e3823, kSmokeCardShader = 0x77ac50;

void (*g_log)(const char*, ...) = nullptr;
volatile LONG g_attempted = 0;
bool g_reported = false;
// The texture the current scroll matrix belongs to, or null. Only compared, never used as an object.
const void* g_scrolled = nullptr;
d3d8::Matrix g_matrix{};    // the game's last stage 0 matrix
bool g_submitting = false;  // the fix itself is setting the matrix
bool g_ownMatrix = false;   // the current draw uses the fix's matrix
bool g_floorSeen = false;
double g_floorStart = 0, g_floorOffset = 0, g_floorWay = 0;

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

// Same gate as the timer: the renderer's first Direct3DCreate8 call. The shader lies in the game's writable data and is
// compiled once the device exists.
void OnDirect3DCreate(const FixContext& context, uintptr_t caller) {
    if (caller != kCreateReturn || InterlockedCompareExchange(&g_attempted, 1, 0) != 0) return;
    if (!IsSupportedGameExecutable())
        context.log("scroll: executable base or SHA-256 differs; smoke cards stay still");
    else if (!ScrollSmokeCards(reinterpret_cast<uint32_t*>(kSmokeCardShader)))
        context.log("scroll: the smoke cards' shader differs; they stay still");
    else
        context.log("scroll: smoke cards move (Steam 1.0.0.175)");
}

void SubmitMatrix(void* device, const d3d8::Matrix& m) {
    g_submitting = true;
    d3d8::MethodAt<d3d8::SetTransform>(device, d3d8::kSetTransform)(device, d3d8::kTexture0, &m);
    g_submitting = false;
}

// The engine binds the texture before it submits the matrix.
void OnTextureTransform(void* device, const d3d8::Matrix& m) {
    if (g_submitting) return;
    g_matrix = m;
    g_scrolled = IsTextureScroll(m) ? BoundTexture(device) : nullptr;
}

// The light that falls through the main menu's window shows the window's rain on the floor. It is the same texture at
// another size, in two layers, so at the game's offset its large drops cross the floor 1.5 times faster than the glass.
// Each layer gets the speed of the same layer of the window.
bool SlowFloorRain(void* device, UINT vertices, UINT primitives) {
    constexpr UINT kFloorVertices = 335, kFloorTriangles = 1177;
    constexpr DWORD kZBias = 47, kLargeDropsBias = 4;
    constexpr double kLargeDrops = 143.6 / 215.9, kSmallDrops = 67.0 / 52.4;  // units per repeat, window / floor
    if (vertices != kFloorVertices || primitives != kFloorTriangles) return false;
    DWORD bias = 0;
    if (FAILED(d3d8::MethodAt<d3d8::GetRenderState>(device, d3d8::kGetRenderState)(device, kZBias, &bias)))
        return false;
    // The game's offset stays between 0 and 1. The floor needs the whole way, or it would jump at each new start.
    const double offset = g_matrix.m[2][1];
    if (!g_floorSeen) g_floorStart = g_floorOffset = offset;
    g_floorSeen = true;
    const double step = offset - g_floorOffset;
    g_floorWay += step - std::round(step);
    g_floorOffset = offset;
    const double floor = g_floorStart + g_floorWay * (bias == kLargeDropsBias ? kLargeDrops : kSmallDrops);
    d3d8::Matrix m = g_matrix;
    m.m[2][1] = static_cast<float>(floor - std::floor(floor));
    SubmitMatrix(device, m);
    return true;
}

bool BeforeIndexedDraw(void* device, UINT vertices, UINT primitives) {
    DWORD flags = kDisable;
    if (!g_scrolled || g_scrolled != BoundTexture(device) ||
        FAILED(d3d8::MethodAt<d3d8::GetTextureStageState>(device, d3d8::kGetTextureStageState)(
            device, 0, kTextureTransformFlags, &flags)) || flags != kDisable ||
        FAILED(d3d8::MethodAt<d3d8::SetTextureStageState>(device, d3d8::kSetTextureStageState)(
            device, 0, kTextureTransformFlags, kCount2))) return false;
    if (!g_reported) g_log("scroll: moving the first scrolling texture");
    g_reported = true;
    g_ownMatrix = SlowFloorRain(device, vertices, primitives);
    return true;
}

void AfterIndexedDraw(void* device) {
    if (g_ownMatrix) SubmitMatrix(device, g_matrix);
    g_ownMatrix = false;
    d3d8::MethodAt<d3d8::SetTextureStageState>(device, d3d8::kSetTextureStageState)(device, 0, kTextureTransformFlags,
                                                                                   kDisable);
}

constexpr Fix MakeFix() {
    Fix fix{L"scroll", Initialize, nullptr, OnDirect3DCreate};
    fix.onTextureTransform = OnTextureTransform;
    fix.onBeforeIndexedDraw = BeforeIndexedDraw;
    fix.onAfterIndexedDraw = AfterIndexedDraw;
    return fix;
}

}  // namespace

extern const Fix kScrollFix = MakeFix();

}  // namespace contracts
