// The shadow fix on a real Direct3D 8 device, with the renderer's states for the shadow pass.
#include "../../src/common/d3d8_min.h"
#include "../../src/fixes/shadows.h"

#include <cstdio>
#include <cstring>
#include <string>

extern "C" uintptr_t g_shadowSetupReturn;
extern "C" uintptr_t g_outlinesBeginReturn;
extern "C" uintptr_t g_outlinesEndReturn;
extern "C" const uint8_t* g_outlinesFlag;

namespace {

int g_outlineCalls[2]{};
void* g_outlineThis = nullptr;
int g_outlineFlag = 0;

// The renderer's start of the outlines puts its states back to their defaults, which leave the alpha out.
void __cdecl RecordOutlines(int flag, uint8_t* renderer, int which) {
    ++g_outlineCalls[which];
    g_outlineFlag = flag & 0xff;
    g_outlineThis = renderer;
    void* device = nullptr;
    std::memcpy(&device, renderer + 0x136d, sizeof device);
    if (which == 0) d3d8::MethodAt<d3d8::SetRenderState>(device, d3d8::kSetRenderState)(device, 168, 7);
}

int g_setupCalls = 0;
void* g_setupThis = nullptr;
int g_setupStarts = 0;
void* g_setupShadow = nullptr;

void __cdecl RecordSetup(void* renderer, int starts, void* shadow) {
    ++g_setupCalls;
    g_setupThis = renderer;
    g_setupStarts = starts;
    g_setupShadow = shadow;
}

}  // namespace

// Replica of the renderer's shadow setup at 0x5ea2c0: its first instructions, its frame and its two stack arguments.
extern "C" __declspec(naked) void ShadowSetupReplica() {
    __asm {
        mov al, [esp+4]
        sub esp, 1ACh
        push dword ptr [esp+1B4h]
        push dword ptr [esp+1B4h]
        push ecx
        call RecordSetup
        add esp, 0Ch
        add esp, 1ACh
        ret 8
    }
}

// Replicas of the functions at 0x5eb720 and 0x5eb780, which start and end the drawing of the outlines. Both begin by
// reading a flag at a fixed address of the game (mov al, [7A237Ch]), so they only run once patched.
extern "C" __declspec(naked) void OutlinesBeginReplica() {
    __asm {
        _emit 0xa0
        _emit 0x7c
        _emit 0x23
        _emit 0x7a
        _emit 0x00
        push 0
        push ecx
        push eax
        call RecordOutlines
        add esp, 0Ch
        ret
    }
}

extern "C" __declspec(naked) void OutlinesEndReplica() {
    __asm {
        _emit 0xa0
        _emit 0x7c
        _emit 0x23
        _emit 0x7a
        _emit 0x00
        push 1
        push ecx
        push eax
        call RecordOutlines
        add esp, 0Ch
        ret
    }
}

namespace {

constexpr DWORD kStencil = 52;
constexpr DWORD kShadowColor = 0xff545253;  // the engine's, which leaves 67% of the light
constexpr int kOnce = 173, kTwice = 117;    // the green of white under one and two layers of it: 255 - 0x52, squared
constexpr UINT kSize = 64;

class Scene {
public:
    bool Create(HWND window) {
        wchar_t path[MAX_PATH]{};
        GetSystemDirectoryW(path, MAX_PATH);
        const HMODULE module = LoadLibraryW((std::wstring(path) + L"\\d3d8.dll").c_str());
        const auto create = module ? reinterpret_cast<d3d8::Create>(GetProcAddress(module, "Direct3DCreate8")) : nullptr;
        d3d_ = create ? create(120) : nullptr;
        d3d8::DisplayMode mode{};
        if (!d3d_ || FAILED(d3d8::MethodAt<d3d8::GetAdapterDisplayMode>(d3d_, d3d8::kGetAdapterDisplayMode)(d3d_, 0,
                                                                                                          &mode)))
            return false;
        d3d8::PresentParameters parameters{};
        parameters.BackBufferWidth = parameters.BackBufferHeight = kSize;
        parameters.BackBufferFormat = mode.Format;
        parameters.BackBufferCount = 1;
        parameters.SwapEffect = 1;
        parameters.hDeviceWindow = window;
        parameters.Windowed = TRUE;
        parameters.EnableAutoDepthStencil = TRUE;
        parameters.AutoDepthStencilFormat = 75;  // D24S8, as the game
        if (FAILED(d3d8::MethodAt<d3d8::CreateDevice>(d3d_, d3d8::kCreateDevice)(d3d_, 0, 1, window, 0x20, &parameters,
                                                                               &device_))) return false;
        using GetSurfaceLevel = HRESULT(WINAPI*)(void*, UINT, void**);
        using GetDepthStencil = HRESULT(WINAPI*)(void*, void**);
        clip_ = Texture(0xffffffff, 0xffffffff);
        cut_ = Texture(0, 0);
        if (FAILED(d3d8::MethodAt<d3d8::CreateTexture>(device_, d3d8::kCreateTexture)(
                device_, kSize, kSize, 1, d3d8::kUsageRenderTarget, 21, 0, &outline_)) ||
            FAILED(d3d8::MethodAt<GetSurfaceLevel>(outline_, 15)(outline_, 0, &outlineSurface_)) ||
            FAILED(d3d8::MethodAt<GetDepthStencil>(device_, 33)(device_, &depth_))) return false;
        using GetBackBuffer = HRESULT(WINAPI*)(void*, UINT, DWORD, void**);
        using CreateImage = HRESULT(WINAPI*)(void*, UINT, UINT, DWORD, void**);
        if (!clip_ || !cut_ ||
            FAILED(d3d8::MethodAt<GetBackBuffer>(device_, 16)(device_, 0, 0, &backBuffer_)) ||
            FAILED(d3d8::MethodAt<CreateImage>(device_, 27)(device_, kSize, kSize, mode.Format, &image_))) return false;
        Render(19, 1);   // SRCBLEND = ZERO
        Render(20, 4);   // DESTBLEND = INVSRCCOLOR
        Render(27, 1);   // ALPHABLENDENABLE
        Render(22, 1);   // CULLMODE = NONE
        Render(14, 0);   // ZWRITEENABLE
        Render(24, 128);  // ALPHAREF, alpha test off
        Render(168, 7);   // COLORWRITEENABLE without alpha: the engine keeps the back buffer's for its glow
        for (DWORD stage = 0; stage < 2; ++stage) {
            Stage(stage, 1, 4);  // COLOROP = MODULATE
            Stage(stage, 2, 2);  // COLORARG1 = TEXTURE
            Stage(stage, 3, stage);  // COLORARG2 = DIFFUSE, then CURRENT
            Stage(stage, 4, 1);  // ALPHAOP = DISABLE
            Stage(stage, 11, stage);
        }
        return true;
    }

    // Draws the character's outline on the right half of its texture, as the engine does, and starts the picture.
    void Begin(bool fixed = true) {
        using SetTexture = HRESULT(WINAPI*)(void*, DWORD, void*);
        d3d8::MethodAt<SceneCall>(device_, 34)(device_);
        d3d8::MethodAt<SetTexture>(device_, 61)(device_, 0, nullptr);
        d3d8::MethodAt<SetTexture>(device_, 61)(device_, 1, nullptr);
        d3d8::MethodAt<d3d8::SetRenderTarget>(device_, d3d8::kSetRenderTarget)(device_, outlineSurface_, nullptr);
        d3d8::MethodAt<d3d8::Clear>(device_, d3d8::kClear)(device_, 0, nullptr, 1, 0, 1.0f, 0);
        Render(27, 0);
        Stage(0, 1, 2);  // COLOROP = SELECTARG1
        Stage(0, 2, 0);  // COLORARG1 = DIFFUSE
        Stage(0, 4, 2);  // ALPHAOP = SELECTARG1
        Stage(0, 5, 0);  // ALPHAARG1 = DIFFUSE
        Stage(1, 1, 1);  // COLOROP = DISABLE
        if (fixed) contracts::BeginOutlines(device_);
        Quad(kSize / 2, kShadowColor, false);
        if (fixed) contracts::EndOutlines(device_);
        Render(27, 1);
        Stage(0, 1, 4);
        Stage(0, 2, 2);
        Stage(0, 4, 1);
        Stage(0, 5, 2);
        Stage(1, 1, 4);
        d3d8::MethodAt<d3d8::SetRenderTarget>(device_, d3d8::kSetRenderTarget)(device_, backBuffer_, depth_);
        d3d8::MethodAt<d3d8::Clear>(device_, d3d8::kClear)(device_, 0, nullptr, 7, 0xffffffff, 1.0f, 0);
    }

    // One layer of the surface over the whole picture. The shadow falls on its right half, or on its left half when
    // mirrored. `cut` is a layer on the light's side of the character.
    void Layer(bool mirrored = false, bool cut = false) {
        using SetTexture = HRESULT(WINAPI*)(void*, DWORD, void*);
        d3d8::MethodAt<SetTexture>(device_, 61)(device_, 0, outline_);
        d3d8::MethodAt<SetTexture>(device_, 61)(device_, 1, cut ? cut_ : clip_);
        Quad(0, 0xffffffff, mirrored);
    }

    // Ends the frame and reads the green of a pixel in the left and in the right half.
    void End(int& left, int& right) {
        using CopyRects = HRESULT(WINAPI*)(void*, void*, const RECT*, UINT, void*, const POINT*);
        using LockSurface = HRESULT(WINAPI*)(void*, d3d8::LockedRect*, const RECT*, DWORD);
        using UnlockSurface = HRESULT(WINAPI*)(void*);
        d3d8::MethodAt<SceneCall>(device_, 35)(device_);
        d3d8::LockedRect locked{};
        left = right = -1;
        if (FAILED(d3d8::MethodAt<CopyRects>(device_, 28)(device_, backBuffer_, nullptr, 0, image_, nullptr)) ||
            FAILED(d3d8::MethodAt<LockSurface>(image_, 9)(image_, &locked, nullptr, 0x10))) return;
        const auto* row = reinterpret_cast<const DWORD*>(static_cast<const BYTE*>(locked.pBits) + 32 * locked.Pitch);
        left = row[12] >> 8 & 0xff;
        right = row[52] >> 8 & 0xff;
        d3d8::MethodAt<UnlockSurface>(image_, 10)(image_);
    }

    void Render(DWORD state, DWORD value) {
        d3d8::MethodAt<d3d8::SetRenderState>(device_, d3d8::kSetRenderState)(device_, state, value);
    }

    // Every render state and stage state the fix could touch.
    std::string States() {
        std::string text;
        const auto add = [&](DWORD value) { text += std::to_string(value) + ' '; };
        DWORD value = 0;
        d3d8::MethodAt<d3d8::GetRenderState>(device_, d3d8::kGetRenderState)(device_, 168, &value);
        add(value);
        for (DWORD state = 7; state < 60; ++state) {
            value = 0;
            d3d8::MethodAt<d3d8::GetRenderState>(device_, d3d8::kGetRenderState)(device_, state, &value);
            add(value);
        }
        for (DWORD stage = 0; stage < 2; ++stage)
            for (DWORD state = 1; state < 7; ++state) {
                value = 0;
                d3d8::MethodAt<d3d8::GetTextureStageState>(device_, d3d8::kGetTextureStageState)(device_, stage, state,
                                                                                               &value);
                add(value);
            }
        return text;
    }

    void* device() const { return device_; }

    void Destroy() {
        for (void* object : {outlineSurface_, outline_, clip_, cut_, image_, depth_, backBuffer_, device_, d3d_})
            if (object) d3d8::MethodAt<d3d8::Release>(object, d3d8::kRelease)(object);
    }

private:
    using SceneCall = HRESULT(WINAPI*)(void*);

    // From `left` to the right edge, over the whole height.
    void Quad(UINT left, DWORD color, bool mirrored) {
        struct Vertex {
            float x, y, z, rhw;
            DWORD color;
            float u0, v0, u1, v1;
        } quad[4];
        for (int i = 0; i < 4; ++i) {
            const float x = static_cast<float>(i & 1), y = static_cast<float>(i >> 1);
            const float u = mirrored ? 1 - x : x;
            quad[i] = {x > 0 ? kSize : static_cast<float>(left), y * kSize, 0.5f, 1, color, u, y, u, y};
        }
        using SetShader = HRESULT(WINAPI*)(void*, DWORD);
        d3d8::MethodAt<SetShader>(device_, 76)(device_, 0x244);  // XYZRHW|DIFFUSE|TEX2
        d3d8::MethodAt<d3d8::DrawPrimitiveUP>(device_, d3d8::kDrawPrimitiveUP)(device_, 5, 2, quad, sizeof quad[0]);
    }

    void Stage(DWORD stage, DWORD state, DWORD value) {
        d3d8::MethodAt<d3d8::SetTextureStageState>(device_, d3d8::kSetTextureStageState)(device_, stage, state, value);
    }

    void* Texture(DWORD left, DWORD right) {
        void* texture = nullptr;
        d3d8::LockedRect locked{};
        if (FAILED(d3d8::MethodAt<d3d8::CreateTexture>(device_, d3d8::kCreateTexture)(device_, 8, 8, 1, 0, 21, 1,
                                                                                    &texture)) ||
            FAILED(d3d8::MethodAt<d3d8::LockRect>(texture, d3d8::kTextureLockRect)(texture, 0, &locked, nullptr, 0)))
            return nullptr;
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x)
                reinterpret_cast<DWORD*>(static_cast<BYTE*>(locked.pBits) + y * locked.Pitch)[x] = x < 4 ? left : right;
        d3d8::MethodAt<d3d8::UnlockRect>(texture, d3d8::kTextureUnlockRect)(texture, 0);
        return texture;
    }

    void* d3d_ = nullptr;
    void* device_ = nullptr;
    void* outline_ = nullptr;
    void* outlineSurface_ = nullptr;
    void* depth_ = nullptr;
    void* clip_ = nullptr;
    void* cut_ = nullptr;
    void* backBuffer_ = nullptr;
    void* image_ = nullptr;
};

int failures = 0;

void Check(bool condition, const char* what) {
    if (condition) return;
    std::printf("FAILED: %s\n", what);
    ++failures;
}

bool Near(int value, int expected) { return value >= expected - 2 && value <= expected + 2; }

uint8_t* CodeOf(void (*function)()) {
    auto* code = reinterpret_cast<uint8_t*>(function);
    if (code[0] == 0xe9) {  // incremental-link thunk
        int32_t relative;
        std::memcpy(&relative, code + 1, sizeof relative);
        code += 5 + relative;
    }
    return code;
}

}  // namespace

int main() {
    const HWND window = CreateWindowExW(0, L"STATIC", L"Contracts shadows", WS_OVERLAPPEDWINDOW, 0, 0, 160, 120, nullptr,
                                        nullptr, GetModuleHandleW(nullptr), nullptr);
    Scene scene;
    if (!window || !scene.Create(window)) {
        std::printf("no Direct3D 8 device\n");
        return 77;
    }
    using contracts::BeginShadow;
    using contracts::EndShadow;
    void* device = scene.device();
    int left, right;

    scene.Begin(false);
    scene.Layer();
    scene.Layer();
    scene.End(left, right);
    std::printf("two layers without the fix: %d, %d\n", left, right);
    Check(left == 255 && Near(right, kTwice), "without the fix two layers are darkened twice");

    const std::string before = scene.States();
    scene.Begin();
    BeginShadow(device);
    scene.Layer();
    BeginShadow(device);  // the same character again, for the surfaces of another camera
    scene.Layer();
    EndShadow(device);
    scene.End(left, right);
    std::printf("two layers with the fix: %d, %d\n", left, right);
    Check(left == 255 && Near(right, kOnce), "with it they are darkened once");
    Check(scene.States() == before, "every state goes back to its value");

    scene.Begin();
    BeginShadow(device);
    scene.Layer();
    scene.Layer(true);
    scene.Layer(false, true);
    EndShadow(device);
    scene.End(left, right);
    Check(Near(left, kOnce) && Near(right, kOnce), "a layer outside the shadow does not protect what lies behind it");

    scene.Begin();
    BeginShadow(device);
    scene.Layer(false, true);
    scene.Layer();
    EndShadow(device);
    scene.End(left, right);
    Check(Near(right, kOnce), "nor does a layer on the light's side of the character");

    scene.Begin();
    for (int character = 0; character < 2; ++character) {
        BeginShadow(device);
        scene.Layer();
        scene.Layer();
        EndShadow(device);
    }
    scene.End(left, right);
    Check(Near(right, kTwice), "the shadows of two characters still add up");

    bool even = true;
    for (int frame = 0; frame < 300; ++frame) {
        scene.Begin();
        BeginShadow(device);
        scene.Layer();
        scene.Layer();
        EndShadow(device);
        scene.End(left, right);
        even = even && Near(right, kOnce);
    }
    Check(even, "the marks start over without losing a shadow");

    scene.Render(kStencil, 1);
    const std::string own = scene.States();
    BeginShadow(device);
    Check(scene.States() == own, "the game's own stencil work is left alone");
    EndShadow(device);
    Check(scene.States() == own, "at the end too");
    scene.Render(kStencil, 0);

    // The patch on replicas of the renderer's functions.
    uint8_t* setup = CodeOf(&ShadowSetupReplica);
    uint8_t* outlinesBegin = CodeOf(&OutlinesBeginReplica);
    uint8_t* outlinesEnd = CodeOf(&OutlinesEndReplica);
    uint8_t renderer[0x1400]{};
    int shadow = 0;
    const uint8_t flag = 0x5a;
    std::memcpy(renderer + 0x136d, &device, sizeof device);
    Check(contracts::PatchShadows(outlinesBegin, outlinesEnd + 1, setup) != nullptr && outlinesBegin[0] == 0xa0 &&
              setup[0] == 0x8a,
          "functions with other bytes are refused and nothing else is patched");
    g_shadowSetupReturn = reinterpret_cast<uintptr_t>(setup) + 10;
    g_outlinesBeginReturn = reinterpret_cast<uintptr_t>(outlinesBegin) + 5;
    g_outlinesEndReturn = reinterpret_cast<uintptr_t>(outlinesEnd) + 5;
    g_outlinesFlag = &flag;
    Check(contracts::PatchShadows(outlinesBegin, outlinesEnd, setup) == nullptr, "the three functions are patched");
    using Outlines = void(__fastcall*)(void*);
    reinterpret_cast<Outlines>(outlinesBegin)(renderer);
    Check(g_outlineCalls[0] == 1 && g_outlineThis == renderer && g_outlineFlag == flag,
          "the start of the outlines runs with the renderer and the game's flag");
    Check(scene.States() != before, "and the outlines get their alpha");
    g_outlineThis = nullptr;
    reinterpret_cast<Outlines>(outlinesEnd)(renderer);
    Check(g_outlineCalls[1] == 1 && g_outlineThis == renderer && g_outlineFlag == flag && scene.States() == before,
          "until their end");
    using Setup = void(__fastcall*)(void*, void*, int, void*);
    const auto run = reinterpret_cast<Setup>(setup);
    run(renderer, nullptr, 1, &shadow);
    Check(g_setupCalls == 1 && g_setupThis == renderer && (g_setupStarts & 0xff) == 1 && g_setupShadow == &shadow,
          "the renderer's own setup runs with its arguments");
    Check(scene.States() != before, "then the fix starts");
    run(renderer, nullptr, 0, nullptr);
    Check(g_setupCalls == 2 && !(g_setupStarts & 0xff) && scene.States() == before, "and ends with the pass");

    scene.Destroy();
    DestroyWindow(window);
    return failures ? 1 : 0;
}
