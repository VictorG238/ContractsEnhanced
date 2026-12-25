// Gives each character's shadow one even darkness (VD-10).
//
// The D3D renderer draws a character's outline into a small texture and projects it onto every surface marked to receive
// shadows (0x5d97a0), multiplying what is already on screen. A street of asphalt with cobbles on top is two surfaces in
// the same place, so the shadow is applied twice there and turns from 67% to 45% of the light at the edge of the
// cobbles. With this fix the stencil buffer remembers which pixels a shadow has already darkened.
#include "shadows.h"

#include "../common/code_patch.h"
#include "../common/d3d8_min.h"
#include "../common/game_build.h"
#include "fix.h"

namespace {

constexpr uintptr_t kCreateReturn = 0x5e3823;
constexpr uintptr_t kOutlinesBegin = 0x5eb720;
constexpr uintptr_t kOutlinesEnd = 0x5eb780;
constexpr uintptr_t kSetup = 0x5ea2c0;
// mov al, [esp+4] / sub esp, 1ACh
constexpr uint8_t kSetupCode[] = {0x8a, 0x44, 0x24, 0x04, 0x81, 0xec, 0xac, 0x01, 0x00, 0x00};
// mov al, [7A237Ch], in both functions
constexpr uint8_t kOutlinesCode[] = {0xa0, 0x7c, 0x23, 0x7a, 0x00};
constexpr size_t kRendererDevice = 0x136d;

}  // namespace

extern "C" uintptr_t g_shadowSetupReturn = kSetup + sizeof kSetupCode;
extern "C" uintptr_t g_outlinesBeginReturn = kOutlinesBegin + sizeof kOutlinesCode;
extern "C" uintptr_t g_outlinesEndReturn = kOutlinesEnd + sizeof kOutlinesCode;
extern "C" const uint8_t* g_outlinesFlag = reinterpret_cast<const uint8_t*>(0x7a237c);

// The renderer's own functions: the replaced instruction, then the rest of them.
extern "C" __declspec(naked) void OutlinesBeginOriginal() {
    __asm {
        mov eax, [g_outlinesFlag]
        mov al, [eax]
        jmp dword ptr [g_outlinesBeginReturn]
    }
}

extern "C" __declspec(naked) void OutlinesEndOriginal() {
    __asm {
        mov eax, [g_outlinesFlag]
        mov al, [eax]
        jmp dword ptr [g_outlinesEndReturn]
    }
}

// The renderer's own setup: the replaced instructions, then the rest of it.
extern "C" __declspec(naked) void ShadowSetupOriginal() {
    __asm {
        mov al, [esp+4]
        sub esp, 1ACh
        jmp dword ptr [g_shadowSetupReturn]
    }
}

namespace contracts {
namespace {

// Direct3D 8 render states, texture stage states and values.
constexpr DWORD kAlphaTestEnable = 15, kAlphaRef = 24, kAlphaFunc = 25, kStencilEnable = 52, kStencilFail = 53,
                kStencilZFail = 54, kStencilPass = 55, kStencilFunc = 56, kStencilRef = 57, kStencilMask = 58,
                kStencilWriteMask = 59;
constexpr DWORD kAlphaOp = 4, kAlphaArg1 = 5, kAlphaArg2 = 6;
constexpr DWORD kKeep = 1, kReplace = 3, kGreater = 5, kNotEqual = 6;
constexpr DWORD kSelectArg1 = 2, kModulate = 4, kCurrent = 1, kTexture = 2;
constexpr int kRenderState = -1;

struct State {
    int stage;  // or kRenderState
    DWORD state, value;
};

// The engine draws the outlines without alpha, which it only keeps in the back buffer for its glow.
constexpr State kColorWrite = {kRenderState, 168 /* COLORWRITEENABLE */, 0xf};
DWORD g_outlinesMask = 0;  // the game's, or 0 outside the drawing of the outlines

// The outline's alpha is opaque inside the shadow, and so is that of stage 1, which cuts the shadow off on the light's
// side of the character. Pixels outside the shadow are rejected, so they do not count as darkened.
State g_states[] = {{0, kAlphaOp, kSelectArg1},
                    {0, kAlphaArg1, kTexture},
                    {1, kAlphaOp, kModulate},
                    {1, kAlphaArg1, kTexture},
                    {1, kAlphaArg2, kCurrent},
                    {kRenderState, kAlphaRef, 0},
                    {kRenderState, kAlphaFunc, kGreater},
                    {kRenderState, kAlphaTestEnable, TRUE},
                    {kRenderState, kStencilFail, kKeep},
                    {kRenderState, kStencilZFail, kKeep},
                    {kRenderState, kStencilPass, kReplace},
                    {kRenderState, kStencilFunc, kNotEqual},
                    {kRenderState, kStencilRef, 0},
                    {kRenderState, kStencilMask, 0xffffffff},
                    {kRenderState, kStencilWriteMask, 0xffffffff},
                    {kRenderState, kStencilEnable, TRUE}};
constexpr size_t kStateCount = sizeof g_states / sizeof g_states[0];
constexpr size_t kRefIndex = 12;

// The game marks pixels with 1 for its sky, at the start of a frame.
constexpr DWORD kFirstMark = 2, kLastMark = 255;

DWORD g_saved[kStateCount]{};
DWORD g_mark = kLastMark;
bool g_active = false;

bool Get(void* device, const State& s, DWORD& value) {
    return SUCCEEDED(
        s.stage == kRenderState
            ? d3d8::MethodAt<d3d8::GetRenderState>(device, d3d8::kGetRenderState)(device, s.state, &value)
            : d3d8::MethodAt<d3d8::GetTextureStageState>(device, d3d8::kGetTextureStageState)(
                  device, static_cast<DWORD>(s.stage), s.state, &value));
}

void Set(void* device, const State& s, DWORD value) {
    if (s.stage == kRenderState)
        d3d8::MethodAt<d3d8::SetRenderState>(device, d3d8::kSetRenderState)(device, s.state, value);
    else
        d3d8::MethodAt<d3d8::SetTextureStageState>(device, d3d8::kSetTextureStageState)(
            device, static_cast<DWORD>(s.stage), s.state, value);
}

using Outlines = void(__fastcall*)(uint8_t*);

void* DeviceOf(uint8_t* renderer) { return *reinterpret_cast<void**>(renderer + kRendererDevice); }

// The renderer's own start puts every state back to its default, so it goes first.
void __fastcall OutlinesBegin(uint8_t* renderer) {
    reinterpret_cast<Outlines>(&OutlinesBeginOriginal)(renderer);
    BeginOutlines(DeviceOf(renderer));
}

void __fastcall OutlinesEnd(uint8_t* renderer) {
    reinterpret_cast<Outlines>(&OutlinesEndOriginal)(renderer);
    EndOutlines(DeviceOf(renderer));
}

// thiscall with two stack arguments: whether the pass starts or ends, and the character's shadow. It starts once per
// character, and again when the surfaces belong to another camera.
void __fastcall ShadowSetup(uint8_t* renderer, void*, int starts, void* shadow) {
    using Setup = void(__fastcall*)(uint8_t*, void*, int, void*);
    void* device = DeviceOf(renderer);
    const bool start = (starts & 0xff) != 0;
    if (!start) EndShadow(device);
    reinterpret_cast<Setup>(&ShadowSetupOriginal)(renderer, nullptr, starts, shadow);
    if (start) BeginShadow(device);
}

volatile LONG g_attempted = 0;

// Same gate as the timer: the renderer's first Direct3DCreate8 call, outside the loader lock.
void OnDirect3DCreate(const FixContext& context, uintptr_t caller) {
    if (caller != kCreateReturn || InterlockedCompareExchange(&g_attempted, 1, 0) != 0) return;
    if (!IsSupportedGameExecutable()) {
        context.log("shadows: executable base or SHA-256 differs");
        return;
    }
    if (const char* error = PatchShadows(reinterpret_cast<uint8_t*>(kOutlinesBegin),
                                         reinterpret_cast<uint8_t*>(kOutlinesEnd), reinterpret_cast<uint8_t*>(kSetup)))
        context.log("shadows: %s", error);
    else
        context.log("shadows: each shadow darkens a surface once (Steam 1.0.0.175)");
}

}  // namespace

void BeginShadow(void* device) {
    if (g_active) return;
    for (size_t i = 0; i < kStateCount; ++i)
        if (!Get(device, g_states[i], g_saved[i])) return;
    if (g_saved[kStateCount - 1]) return;
    g_mark = g_mark == kLastMark ? kFirstMark : g_mark + 1;
    g_states[kRefIndex].value = g_mark;
    for (const State& s : g_states) Set(device, s, s.value);
    g_active = true;
}

// The engine caches the states it set, so every one goes back to its value.
void EndShadow(void* device) {
    if (!g_active) return;
    for (size_t i = kStateCount; i-- > 0;) Set(device, g_states[i], g_saved[i]);
    g_active = false;
}

void BeginOutlines(void* device) {
    DWORD mask = 0;
    if (g_outlinesMask || !Get(device, kColorWrite, mask) || !mask || mask == kColorWrite.value) return;
    Set(device, kColorWrite, kColorWrite.value);
    g_outlinesMask = mask;
}

void EndOutlines(void* device) {
    if (!g_outlinesMask) return;
    Set(device, kColorWrite, g_outlinesMask);
    g_outlinesMask = 0;
}

// In this order, stopping after any of them leaves the game's picture as it was.
const char* PatchShadows(uint8_t* outlinesBegin, uint8_t* outlinesEnd, uint8_t* setup) {
    if (const char* error = WriteJump(outlinesEnd, kOutlinesCode, sizeof kOutlinesCode,
                                      reinterpret_cast<const void*>(&OutlinesEnd))) return error;
    if (const char* error = WriteJump(outlinesBegin, kOutlinesCode, sizeof kOutlinesCode,
                                      reinterpret_cast<const void*>(&OutlinesBegin))) return error;
    return WriteJump(setup, kSetupCode, sizeof kSetupCode, reinterpret_cast<const void*>(&ShadowSetup));
}

extern const Fix kShadowsFix = {L"shadows", nullptr, nullptr, OnDirect3DCreate};

}  // namespace contracts
