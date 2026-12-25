#include "../../src/common/d3d8_min.h"
#include "../../src/fixes/twosided.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace {

std::string ReadAll(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
}

// Capture mode: one textured triangle in the frame after the first Present, written by the capture diagnostic.
int RunCapture(void* device, const std::filesystem::path& directory, const std::filesystem::path& log) {
    using SetTexture = HRESULT(WINAPI*)(void*, DWORD, void*);
    using SetVertexShader = HRESULT(WINAPI*)(void*, DWORD);
    using Scene = HRESULT(WINAPI*)(void*);
    constexpr int kBeginScene = 34, kEndScene = 35, kSetTexture = 61, kSetVertexShader = 76;
    constexpr DWORD kA8R8G8B8 = 21, kManaged = 1, kSrcBlend = 19, kSrcAlpha = 5, kBlendEnable = 27;

    void* texture = nullptr;
    if (FAILED(d3d8::MethodAt<d3d8::CreateTexture>(device, d3d8::kCreateTexture)(device, 8, 8, 1, 0, kA8R8G8B8,
                                                                                  kManaged, &texture))) return 1;
    d3d8::LockedRect locked{};
    if (FAILED(d3d8::MethodAt<d3d8::LockRect>(texture, d3d8::kTextureLockRect)(texture, 0, &locked, nullptr, 0)))
        return 1;
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
            reinterpret_cast<DWORD*>(static_cast<BYTE*>(locked.pBits) + y * locked.Pitch)[x] = 0xff20c040u;
    d3d8::MethodAt<d3d8::UnlockRect>(texture, d3d8::kTextureUnlockRect)(texture, 0);

    const auto present = d3d8::MethodAt<d3d8::Present>(device, d3d8::kPresent);
    if (FAILED(present(device, nullptr, nullptr, nullptr, nullptr))) return 1;  // capture starts after this one
    struct Vertex {
        float x, y, z, rhw;
        DWORD color;
        float u, v;
    } triangle[3] = {{10, 10, 0.5f, 1, 0xffffffff, 0, 0}, {100, 10, 0.5f, 1, 0xffffffff, 1, 0},
                     {10, 100, 0.5f, 1, 0xffffffff, 0, 1}};
    d3d8::MethodAt<Scene>(device, kBeginScene)(device);
    d3d8::MethodAt<SetTexture>(device, kSetTexture)(device, 0, texture);
    d3d8::MethodAt<SetVertexShader>(device, kSetVertexShader)(device, 0x144);  // XYZRHW|DIFFUSE|TEX1
    d3d8::MethodAt<d3d8::SetRenderState>(device, d3d8::kSetRenderState)(device, kBlendEnable, 1);
    d3d8::MethodAt<d3d8::SetRenderState>(device, d3d8::kSetRenderState)(device, kSrcBlend, kSrcAlpha);
    const HRESULT drawn = d3d8::MethodAt<d3d8::DrawPrimitiveUP>(device, d3d8::kDrawPrimitiveUP)(
        device, 4 /* TRIANGLELIST */, 1, triangle, sizeof(Vertex));
    d3d8::MethodAt<Scene>(device, kEndScene)(device);
    if (FAILED(drawn) || FAILED(present(device, nullptr, nullptr, nullptr, nullptr))) return 1;
    d3d8::MethodAt<SetTexture>(device, kSetTexture)(device, 0, nullptr);
    d3d8::MethodAt<d3d8::Release>(texture, d3d8::kRelease)(texture);

    const auto root = directory / L"contracts-enhanced-capture";
    std::filesystem::path frame, png;
    if (std::filesystem::is_directory(root))
        for (const auto& folder : std::filesystem::directory_iterator(root))
            for (const auto& file : std::filesystem::directory_iterator(folder.path())) {
                if (file.path().filename() == L"frame.txt") frame = file.path();
                if (file.path().extension() == L".png") png = file.path();
            }
    const std::string text = frame.empty() ? std::string() : ReadAll(frame);
    const std::string image = png.empty() ? std::string() : ReadAll(png);
    const std::string diagnostics = ReadAll(log);
    std::printf("%s\n", text.c_str());
    const bool ok = text.find("#1 DPUP TRILIST prims=1 verts=0 vs=0x144(XYZRHW|DIFFUSE|TEX1)") != std::string::npos &&
                    text.find("ALPHABLENDENABLE=1") != std::string::npos &&
                    text.find("SRCBLEND=SRCALPHA") != std::string::npos &&
                    text.find("8x8 A8R8G8B8 usage=0x0 pool=1 levels=1") != std::string::npos &&
                    text.find("1 draws (1 written)") != std::string::npos &&
                    image.compare(1, 3, "PNG") == 0 &&
                    diagnostics.find("capture: caps DeviceType=0x1") != std::string::npos &&
                    diagnostics.find("capture: CreateTexture 8x8 levels=1 usage=0x0 format=A8R8G8B8 pool=1") !=
                        std::string::npos &&
                    diagnostics.find("capture: wrote ") != std::string::npos;
    return ok ? 0 : 1;
}

// Two-sided mode: draws clockwise quads (culled by CULLMODE=CW, the engine's setting) and reads the back buffer.
class TwoSidedScene {
public:
    explicit TwoSidedScene(void* device) : device_(device) {}

    enum Pattern { Fence, Grille, Opaque };

    // A 64x32 texture of one colour in 8x8 cells whose first texels are solid and the rest clear. The fence has as
    // many solid texels per cell as its real alpha means ask for.
    void* Texture(DWORD color, Pattern pattern) {
        void* texture = nullptr;
        d3d8::LockedRect locked{};
        if (FAILED(d3d8::MethodAt<d3d8::CreateTexture>(device_, d3d8::kCreateTexture)(device_, 64, 32, 1, 0, 21, 1,
                                                                                      &texture)) ||
            FAILED(d3d8::MethodAt<d3d8::LockRect>(texture, d3d8::kTextureLockRect)(texture, 0, &locked, nullptr, 0)))
            return nullptr;
        for (int y = 0; y < 32; ++y)
            for (int x = 0; x < 64; ++x) {
                const int solid = pattern == Fence ? contracts::kFenceAlpha[y / 8][x / 8] * 64 / 255
                                  : pattern == Grille ? 32 : 64;
                reinterpret_cast<DWORD*>(static_cast<BYTE*>(locked.pBits) + y * locked.Pitch)[x] =
                    color | (y % 8 * 8 + x % 8 < solid ? 0xff000000u : 0u);
            }
        d3d8::MethodAt<d3d8::UnlockRect>(texture, d3d8::kTextureUnlockRect)(texture, 0);
        return texture;
    }

    bool Create() {
        using CreateBuffer = HRESULT(WINAPI*)(void*, UINT, DWORD, DWORD, DWORD, void**);
        using LockBuffer = HRESULT(WINAPI*)(void*, UINT, UINT, BYTE**, DWORD);
        using UnlockBuffer = HRESULT(WINAPI*)(void*);
        using CreateImage = HRESULT(WINAPI*)(void*, UINT, UINT, DWORD, void**);
        using GetBackBuffer = HRESULT(WINAPI*)(void*, UINT, DWORD, void**);
        BYTE* data = nullptr;
        if (FAILED(d3d8::MethodAt<CreateBuffer>(device_, 23)(device_, 8 * sizeof(Vertex), 0, kFvf, 1, &vertices_)) ||
            FAILED(d3d8::MethodAt<CreateBuffer>(device_, 24)(device_, 6 * sizeof(WORD), 0, 101, 1, &indices_)) ||
            FAILED(d3d8::MethodAt<LockBuffer>(vertices_, 11)(vertices_, 0, 0, &data, 0))) return false;
        // Quad 0 is near and clockwise, quad 1 is far and counter-clockwise. A texel covers 2x4 pixels.
        for (int quad = 0; quad < 2; ++quad)
            for (int i = 0; i < 4; ++i) {
                const float u = static_cast<float>(i & 1), v = static_cast<float>(i >> 1);
                const float x = quad ? 1 - u : u;
                reinterpret_cast<Vertex*>(data)[quad * 4 + i] = {128 * x, 128 * v, quad ? 0.8f : 0.3f, 1,
                                                                 0xff808080u, x, v};
            }
        d3d8::MethodAt<UnlockBuffer>(vertices_, 12)(vertices_);
        if (FAILED(d3d8::MethodAt<LockBuffer>(indices_, 11)(indices_, 0, 0, &data, 0))) return false;
        const WORD order[6] = {0, 1, 2, 2, 1, 3};
        std::memcpy(data, order, sizeof order);
        d3d8::MethodAt<UnlockBuffer>(indices_, 12)(indices_);
        d3d8::SurfaceDesc desc{};
        if (FAILED(d3d8::MethodAt<GetBackBuffer>(device_, 16)(device_, 0, 0, &backBuffer_)) ||
            FAILED(d3d8::MethodAt<d3d8::GetSurfaceDesc>(backBuffer_, d3d8::kSurfaceGetDesc)(backBuffer_, &desc)) ||
            FAILED(d3d8::MethodAt<CreateImage>(device_, 27)(device_, desc.Width, desc.Height, desc.Format, &image_)))
            return false;
        using SetStream = HRESULT(WINAPI*)(void*, UINT, void*, UINT);
        using SetShader = HRESULT(WINAPI*)(void*, DWORD);
        d3d8::MethodAt<SetStream>(device_, 83)(device_, 0, vertices_, sizeof(Vertex));
        d3d8::MethodAt<SetShader>(device_, 76)(device_, kFvf);
        State(19, 5);    // SRCBLEND = SRCALPHA
        State(20, 6);    // DESTBLEND = INVSRCALPHA
        State(27, 1);    // ALPHABLENDENABLE
        State(22, 2);    // CULLMODE = CW
        State(24, 128);  // ALPHAREF, alpha test off
        return true;
    }

    void Begin() {
        d3d8::MethodAt<d3d8::Clear>(device_, d3d8::kClear)(device_, 0, nullptr, 3, 0xff000000, 1.0f, 0);
        d3d8::MethodAt<Scene>(device_, 34)(device_);
    }

    void Draw(int quad, void* texture) {
        using SetTexture = HRESULT(WINAPI*)(void*, DWORD, void*);
        using SetIndices = HRESULT(WINAPI*)(void*, void*, UINT);
        d3d8::MethodAt<SetTexture>(device_, 61)(device_, 0, texture);
        d3d8::MethodAt<SetIndices>(device_, 85)(device_, indices_, quad * 4);
        d3d8::MethodAt<d3d8::DrawIndexedPrimitive>(device_, d3d8::kDrawIndexedPrimitive)(device_, 4, 0, 4, 0, 2);
        d3d8::MethodAt<SetTexture>(device_, 61)(device_, 0, nullptr);
    }

    // Colour without alpha at texel (20, 8), which is solid in every pattern, or at (20, 14), which only Opaque fills.
    DWORD End(bool solid) {
        using CopyRects = HRESULT(WINAPI*)(void*, void*, const RECT*, UINT, void*, const POINT*);
        using LockSurface = HRESULT(WINAPI*)(void*, d3d8::LockedRect*, const RECT*, DWORD);
        using UnlockSurface = HRESULT(WINAPI*)(void*);
        d3d8::MethodAt<Scene>(device_, 35)(device_);
        d3d8::LockedRect locked{};
        if (FAILED(d3d8::MethodAt<CopyRects>(device_, 28)(device_, backBuffer_, nullptr, 0, image_, nullptr)) ||
            FAILED(d3d8::MethodAt<LockSurface>(image_, 9)(image_, &locked, nullptr, 0x10))) return 0xffffffff;
        const int y = solid ? 34 : 58;
        const DWORD color = reinterpret_cast<const DWORD*>(static_cast<const BYTE*>(locked.pBits) +
                                                           y * locked.Pitch)[41] & 0xffffff;
        d3d8::MethodAt<UnlockSurface>(image_, 10)(image_);
        return color;
    }

    void State(DWORD state, DWORD value) {
        d3d8::MethodAt<d3d8::SetRenderState>(device_, d3d8::kSetRenderState)(device_, state, value);
    }

    DWORD State(DWORD state) {
        DWORD value = 0xffffffff;
        d3d8::MethodAt<d3d8::GetRenderState>(device_, d3d8::kGetRenderState)(device_, state, &value);
        return value;
    }

    void Destroy() {
        for (void* object : {vertices_, indices_, image_, backBuffer_})
            if (object) d3d8::MethodAt<d3d8::Release>(object, d3d8::kRelease)(object);
    }

private:
    using Scene = HRESULT(WINAPI*)(void*);
    static constexpr DWORD kFvf = 0x144;  // XYZRHW|DIFFUSE|TEX1
    struct Vertex {
        float x, y, z, rhw;
        DWORD color;
        float u, v;
    };
    void* device_;
    void* vertices_ = nullptr;
    void* indices_ = nullptr;
    void* backBuffer_ = nullptr;
    void* image_ = nullptr;
};

int RunTwoSided(void* device, bool enabled) {
    TwoSidedScene scene(device);
    if (!scene.Create()) return 1;
    void* fence = scene.Texture(0x00ff00, TwoSidedScene::Fence);
    void* grille = scene.Texture(0x00ff00, TwoSidedScene::Grille);
    void* backdrop = scene.Texture(0x0000ff, TwoSidedScene::Opaque);
    if (!fence || !grille || !backdrop) return 1;
    int failures = 0;
    const auto check = [&](bool condition, const char* what) {
        if (condition) return;
        std::printf("FAILED: %s\n", what);
        ++failures;
    };
    const auto seen = [&](void* texture) {
        scene.Begin();
        scene.Draw(0, texture);
        return scene.End(true) != 0;
    };
    check(seen(fence) == enabled, "the back of the fence is drawn only with the fix");
    check(seen(fence) == enabled, "the remembered verdict gives the same result");
    check(scene.State(22) == 2 && scene.State(15) == 0 && scene.State(24) == 128 && scene.State(25) == 8,
          "the draw leaves the render states as they were");
    check(!seen(grille), "the back of another grille stays culled");
    check(!seen(backdrop), "the back of an opaque texture stays culled");
    scene.State(22, 3);  // the near quad now faces the camera and the far one does not
    scene.Begin();
    scene.Draw(0, fence);
    scene.State(22, 2);
    scene.Draw(1, backdrop);
    check((scene.End(false) != 0) == enabled, "the fence's holes hide what is behind only without the fix");
    for (void* texture : {fence, grille, backdrop})
        d3d8::MethodAt<d3d8::Release>(texture, d3d8::kRelease)(texture);
    scene.Destroy();
    return failures ? 1 : 0;
}

// Scroll mode: a full-screen quad with a texture whose upper half is green and lower half blue.
int RunScroll(void* device) {
    using CreateBuffer = HRESULT(WINAPI*)(void*, UINT, DWORD, DWORD, DWORD, void**);
    using LockBuffer = HRESULT(WINAPI*)(void*, UINT, UINT, BYTE**, DWORD);
    using UnlockBuffer = HRESULT(WINAPI*)(void*);
    using SetTexture = HRESULT(WINAPI*)(void*, DWORD, void*);
    using SetStream = HRESULT(WINAPI*)(void*, UINT, void*, UINT);
    using SetShader = HRESULT(WINAPI*)(void*, DWORD);
    constexpr DWORD kFvf = 0x102;  // XYZ|TEX1: texture matrices do not apply to transformed vertices
    constexpr DWORD kFlags = 24;   // D3DTSS_TEXTURETRANSFORMFLAGS
    TwoSidedScene scene(device);
    void* textures[2]{};
    void* vertices = nullptr;
    BYTE* data = nullptr;
    if (!scene.Create()) return 1;
    for (void*& texture : textures) {
        d3d8::LockedRect locked{};
        texture = scene.Texture(0x00ff00, TwoSidedScene::Opaque);
        if (!texture || FAILED(d3d8::MethodAt<d3d8::LockRect>(texture, d3d8::kTextureLockRect)(texture, 0, &locked,
                                                                                               nullptr, 0))) return 1;
        for (int y = 16; y < 32; ++y)
            for (int x = 0; x < 64; ++x)
                reinterpret_cast<DWORD*>(static_cast<BYTE*>(locked.pBits) + y * locked.Pitch)[x] = 0xff0000ff;
        d3d8::MethodAt<d3d8::UnlockRect>(texture, d3d8::kTextureUnlockRect)(texture, 0);
    }
    if (FAILED(d3d8::MethodAt<CreateBuffer>(device, 23)(device, 4 * 5 * sizeof(float), 0, kFvf, 1, &vertices)) ||
        FAILED(d3d8::MethodAt<LockBuffer>(vertices, 11)(vertices, 0, 0, &data, 0))) return 1;
    const float quad[4][5] = {{-1, 1, 0.5f, 0, 0}, {1, 1, 0.5f, 1, 0}, {-1, -1, 0.5f, 0, 1}, {1, -1, 0.5f, 1, 1}};
    std::memcpy(data, quad, sizeof quad);
    d3d8::MethodAt<UnlockBuffer>(vertices, 12)(vertices);
    d3d8::MethodAt<SetStream>(device, 83)(device, 0, vertices, sizeof quad[0]);
    d3d8::MethodAt<SetShader>(device, 76)(device, kFvf);
    scene.State(137, 0);  // LIGHTING off
    scene.State(22, 1);   // CULLMODE = NONE

    int failures = 0;
    const auto check = [&](bool condition, const char* what) {
        if (condition) return;
        std::printf("FAILED: %s\n", what);
        ++failures;
    };
    // The engine's order: texture, then its matrix, then the draw.
    const auto color = [&](float offset, void* bound, void* drawn) {
        const d3d8::Matrix m = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, offset, 1, 0}, {0, 0, 0, 1}}};
        d3d8::MethodAt<SetTexture>(device, 61)(device, 0, bound);
        d3d8::MethodAt<d3d8::SetTransform>(device, d3d8::kSetTransform)(device, d3d8::kTexture0, &m);
        scene.Begin();
        scene.Draw(0, drawn);
        return scene.End(true);
    };
    const auto flags = [&] {
        DWORD value = 0xffffffff;
        d3d8::MethodAt<d3d8::GetTextureStageState>(device, d3d8::kGetTextureStageState)(device, 0, kFlags, &value);
        return value;
    };
    check(color(0, textures[0], textures[0]) == 0x00ff00, "a still texture stays where it is");
    check(color(0.5f, textures[0], textures[0]) == 0x0000ff, "a scrolling texture moves");
    check(flags() == 0, "the draw leaves the texture transform off");
    check(color(0.5f, textures[0], textures[1]) == 0x00ff00, "another texture does not take over the movement");
    d3d8::MethodAt<d3d8::SetTextureStageState>(device, d3d8::kSetTextureStageState)(device, 0, kFlags, 2);
    check(color(0.5f, textures[0], textures[0]) == 0x0000ff && flags() == 2, "the game's own transform is kept");
    d3d8::MethodAt<d3d8::SetTextureStageState>(device, d3d8::kSetTextureStageState)(device, 0, kFlags, 0);

    // The main menu's floor: a mesh of 335 vertices and 1177 triangles, here the same quad and nothing else.
    constexpr UINT kVertices = 335, kTriangles = 1177;
    constexpr DWORD kZBias = 47;
    void* floorVertices = nullptr;
    void* floorIndices = nullptr;
    if (FAILED(d3d8::MethodAt<CreateBuffer>(device, 23)(device, kVertices * sizeof quad[0], 0, kFvf, 1, &floorVertices)) ||
        FAILED(d3d8::MethodAt<CreateBuffer>(device, 24)(device, kTriangles * 3 * sizeof(WORD), 0, 101, 1, &floorIndices)) ||
        FAILED(d3d8::MethodAt<LockBuffer>(floorVertices, 11)(floorVertices, 0, 0, &data, 0))) return 1;
    std::memset(data, 0, kVertices * sizeof quad[0]);
    std::memcpy(data, quad, sizeof quad);
    d3d8::MethodAt<UnlockBuffer>(floorVertices, 12)(floorVertices);
    if (FAILED(d3d8::MethodAt<LockBuffer>(floorIndices, 11)(floorIndices, 0, 0, &data, 0))) return 1;
    std::memset(data, 0, kTriangles * 3 * sizeof(WORD));
    const WORD order[6] = {0, 1, 2, 2, 1, 3};
    std::memcpy(data, order, sizeof order);
    d3d8::MethodAt<UnlockBuffer>(floorIndices, 12)(floorIndices);
    const auto floorColor = [&](float offset, DWORD layer) {
        using SetIndices = HRESULT(WINAPI*)(void*, void*, UINT);
        const d3d8::Matrix m = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, offset, 1, 0}, {0, 0, 0, 1}}};
        d3d8::Matrix after{};
        d3d8::MethodAt<SetStream>(device, 83)(device, 0, floorVertices, sizeof quad[0]);
        d3d8::MethodAt<SetTexture>(device, 61)(device, 0, textures[0]);
        d3d8::MethodAt<d3d8::SetTransform>(device, d3d8::kSetTransform)(device, d3d8::kTexture0, &m);
        scene.State(kZBias, layer);
        scene.Begin();
        d3d8::MethodAt<SetIndices>(device, 85)(device, floorIndices, 0);
        d3d8::MethodAt<d3d8::DrawIndexedPrimitive>(device, d3d8::kDrawIndexedPrimitive)(device, 4, 0, kVertices, 0,
                                                                                        kTriangles);
        d3d8::MethodAt<d3d8::GetTransform>(device, d3d8::kGetTransform)(device, d3d8::kTexture0, &after);
        check(std::memcmp(&m, &after, sizeof m) == 0, "the draw leaves the game's texture matrix as it was");
        const DWORD result = scene.End(true);
        d3d8::MethodAt<SetStream>(device, 83)(device, 0, vertices, sizeof quad[0]);
        return result;
    };
    // The game's offset runs down from 1 to 0 and starts again. The point looked at is 0.19 down the texture.
    constexpr DWORD kLarge = 4, kSmall = 2;
    DWORD largeDrops[3]{}, smallDrops[3]{}, window[3]{};
    int stop = 0;
    for (int step = 0; step <= 66; ++step) {
        const float offset = step ? 1 - 0.01f * step : 1.0f;
        const DWORD now[2] = {floorColor(offset, kLarge), floorColor(offset, kSmall)};
        if (step != 24 && step != 50 && step != 66) continue;
        largeDrops[stop] = now[0];
        smallDrops[stop] = now[1];
        window[stop++] = color(offset, textures[0], textures[0]);
    }
    constexpr DWORD kGreen = 0x00ff00, kBlue = 0x0000ff;
    check(window[0] == kBlue && window[1] == kBlue && window[2] == kBlue, "the window keeps the game's speed");
    check(largeDrops[0] == kGreen && largeDrops[1] == kBlue && largeDrops[2] == kBlue,
          "the floor's large drops run at 0.67 of it");
    check(smallDrops[0] == kBlue && smallDrops[1] == kBlue && smallDrops[2] == kGreen,
          "the floor's small drops run at 1.28 of it");
    // Past the point where the game's offset starts again: 0.19 - 1.2 * 0.665 = -0.61, a green spot.
    DWORD wrapped = 0;
    for (int step = 67; step <= 120; ++step) wrapped = floorColor(step < 100 ? 1 - 0.01f * step : 2 - 0.01f * step, kLarge);
    check(wrapped == kGreen, "the floor does not jump when the game's offset starts again");
    for (void* object : {floorVertices, floorIndices})
        d3d8::MethodAt<d3d8::Release>(object, d3d8::kRelease)(object);
    for (void* object : {textures[0], textures[1], vertices})
        d3d8::MethodAt<d3d8::Release>(object, d3d8::kRelease)(object);
    scene.Destroy();
    return failures ? 1 : 0;
}

// Reticle mode: a quad behind an opaque one, drawn with the depth test and the world matrix of a scope's cross.
int RunReticle(void* device) {
    TwoSidedScene scene(device);
    if (!scene.Create()) return 1;
    void* front = scene.Texture(0x0000ff, TwoSidedScene::Opaque);
    void* cross = scene.Texture(0x00ff00, TwoSidedScene::Opaque);
    if (!front || !cross) return 1;
    int failures = 0;
    const auto check = [&](bool condition, const char* what) {
        if (condition) return;
        std::printf("FAILED: %s\n", what);
        ++failures;
    };
    constexpr DWORD kZWrite = 14, kZFuncState = 23;
    const auto seen = [&](const d3d8::Matrix& world, DWORD zWrite) {
        const d3d8::Matrix identity = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
        const auto setTransform = d3d8::MethodAt<d3d8::SetTransform>(device, d3d8::kSetTransform);
        setTransform(device, d3d8::kWorld, &identity);
        scene.State(22, 1);  // CULLMODE = NONE
        scene.State(kZWrite, 1);
        scene.Begin();
        scene.Draw(0, front);
        setTransform(device, d3d8::kWorld, &world);
        scene.State(kZWrite, zWrite);
        scene.Draw(1, cross);
        const DWORD color = scene.End(true);
        check(scene.State(kZFuncState) == d3d8::kCmpLessEqual, "the draw leaves the depth test as it was");
        check(color == 0x008000 || color == 0x000080, "one of the two quads is seen");  // half of each colour
        return color == 0x008000;
    };
    check(seen({{{1, 0, 0, 0}, {0, 0, -1, 0}, {0, 1, 0, 0}, {0, 0, 505, 1}}}, 0), "the cross is seen in front of the world");
    check(!seen({{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}}, 0), "smoke and sparks stay behind it");
    check(!seen({{{1, 0, 0, 0}, {0, 0, -1, 0}, {0, 1, 0, 0}, {3, 0, 505, 1}}}, 0), "so does what is off the camera's axis");
    check(!seen({{{0, 0, 1, 0}, {0, 1, 0, 0}, {-1, 0, 0, 0}, {0, 0, 505, 1}}}, 0), "and what is turned");
    check(!seen({{{1, 0, 0, 0}, {0, 0, -1, 0}, {0, 1, 0, 0}, {0, 0, 505, 1}}}, 1), "and what fills the depth buffer");
    for (void* texture : {front, cross}) d3d8::MethodAt<d3d8::Release>(texture, d3d8::kRelease)(texture);
    scene.Destroy();
    return failures ? 1 : 0;
}

// Glow mode: the size of the texture the game gets for the one it asks for.
int RunGlow(void* device, d3d8::PresentParameters& parameters) {
    int failures = 0;
    const auto check = [&](UINT width, UINT height, DWORD usage, UINT expectedWidth, UINT expectedHeight) {
        void* texture = nullptr;
        d3d8::SurfaceDesc desc{};
        if (SUCCEEDED(d3d8::MethodAt<d3d8::CreateTexture>(device, d3d8::kCreateTexture)(
                device, width, height, 1, usage, 21 /* A8R8G8B8 */, usage ? 0 : 1, &texture))) {
            d3d8::MethodAt<d3d8::GetLevelDesc>(texture, d3d8::kTextureGetLevelDesc)(texture, 0, &desc);
            d3d8::MethodAt<d3d8::Release>(texture, d3d8::kRelease)(texture);
        }
        if (desc.Width == expectedWidth && desc.Height == expectedHeight) return;
        std::printf("FAILED: %ux%u usage %lu gave %ux%u\n", width, height, usage, desc.Width, desc.Height);
        ++failures;
    };
    check(640, 360, 1, 427, 240);
    check(320, 180, 1, 320, 180);
    check(1280, 720, 1, 1280, 720);
    check(640, 360, 0, 640, 360);
    parameters.BackBufferWidth = 1024;
    parameters.BackBufferHeight = 768;
    if (FAILED(d3d8::MethodAt<d3d8::Reset>(device, d3d8::kReset)(device, &parameters))) return 1;
    check(512, 384, 1, 320, 240);
    check(640, 360, 1, 640, 360);
    return failures ? 1 : 0;
}

// Textures mode: the texture formats the game is told it can use.
int RunTextures(void* d3d, DWORD adapterFormat) {
    int failures = 0;
    const auto check = [&](DWORD format, DWORD resourceType, bool expected, const char* what) {
        if (SUCCEEDED(d3d8::MethodAt<d3d8::CheckDeviceFormat>(d3d, d3d8::kCheckDeviceFormat)(
                d3d, 0, 1, adapterFormat, 0, resourceType, format)) == expected) return;
        std::printf("FAILED: %s\n", what);
        ++failures;
    };
    check(26, 3, false, "A4R4G4B4 textures are not offered");
    check(25, 3, false, "A1R5G5B5 textures are not offered");
    check(21, 3, true, "A8R8G8B8 textures are");
    check(0x33545844, 3, true, "DXT3 textures are");
    return failures ? 1 : 0;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 4) return 1;
    const std::wstring_view run = argv[3];
    const bool active = run == L"active";
    const bool captureMode = run == L"capture";
    const bool twoSided = run == L"twosided";
    const bool oneSided = run == L"onesided";
    const bool glow = run == L"glow";
    const bool scroll = run == L"scroll";
    const bool textures = run == L"textures";
    const bool reticle = run == L"reticle";
    const std::filesystem::path directory = std::filesystem::absolute(argv[2]);
    std::filesystem::remove_all(directory / L"contracts-enhanced-capture");
    std::filesystem::create_directories(directory);
    const auto dll = directory / L"d3d8.dll";
    std::filesystem::copy_file(argv[1], dll, std::filesystem::copy_options::overwrite_existing);
    const auto log = directory / L"contracts-enhanced.log";
    std::ofstream(log, std::ios::trunc).close();
    std::ofstream(directory / L"contracts-enhanced.ini") <<
        (captureMode ? "[log]\nLevel=1\n[capture]\nEnabled=1\nAtPresent=1\n"
         : twoSided ? "[log]\nLevel=1\n[twosided]\nEnabled=1\n"
         : oneSided ? "[log]\nLevel=1\n[twosided]\nEnabled=0\n"
         : glow ? "[log]\nLevel=1\n[glow]\nEnabled=1\n"
         : scroll ? "[log]\nLevel=1\n[scroll]\nEnabled=1\n"
         : textures ? "[log]\nLevel=1\n[textures]\nEnabled=1\n"
         : reticle ? "[log]\nLevel=1\n[reticle]\nEnabled=1\n"
         : active ?"[log]\nLevel=2\n[framelimit]\nEnabled=1\nMaxFps=30\n[timer]\nEnabled=1\n"
                  "[menuscale]\nEnabled=1\nScale=2.25\n[aspect]\nEnabled=1\n"
                : "[log]\nLevel=0\n[framelimit]\nEnabled=1x\n[timer]\nEnabled=1x\n");

    HMODULE module = LoadLibraryW(dll.c_str());
    auto create = module ? reinterpret_cast<d3d8::Create>(GetProcAddress(module, "Direct3DCreate8")) : nullptr;
    if (!create) return 1;
    constexpr UINT sdkVersion = 120;
    void* d3d = create(sdkVersion);
    if (!d3d) return 1;

    const HWND window = CreateWindowExW(0, L"STATIC", L"Contracts D3D8 smoke", WS_OVERLAPPEDWINDOW,
                                       0, 0, 320, 240, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!window) return 1;
    d3d8::DisplayMode mode{};
    if (FAILED(d3d8::MethodAt<d3d8::GetAdapterDisplayMode>(d3d, d3d8::kGetAdapterDisplayMode)(d3d, 0, &mode)))
        return 1;
    if (textures) {
        const int status = RunTextures(d3d, mode.Format);
        d3d8::MethodAt<d3d8::Release>(d3d, d3d8::kRelease)(d3d);
        DestroyWindow(window);
        return status;
    }
    d3d8::PresentParameters parameters{};
    parameters.BackBufferWidth = 320;
    parameters.BackBufferHeight = 180;
    parameters.BackBufferFormat = mode.Format;
    parameters.BackBufferCount = 1;
    parameters.SwapEffect = 1;  // D3DSWAPEFFECT_DISCARD
    parameters.hDeviceWindow = window;
    parameters.Windowed = TRUE;
    if (twoSided || oneSided || scroll || reticle) {
        parameters.EnableAutoDepthStencil = TRUE;
        parameters.AutoDepthStencilFormat = 80;  // D3DFMT_D16
    }
    if (glow) {
        parameters.BackBufferWidth = 1280;
        parameters.BackBufferHeight = 720;
    }
    void* device = nullptr;
    const HRESULT result = d3d8::MethodAt<d3d8::CreateDevice>(d3d, d3d8::kCreateDevice)(
        d3d, 0, 1, window, 0x20 /* software vertex processing */, &parameters, &device);
    if (FAILED(result) || !device) {
        std::printf("D3D8 HAL CreateDevice failed: 0x%08lx\n", result);
        return result == static_cast<HRESULT>(0x8876086aL) ? 77 : 1;  // D3DERR_NOTAVAILABLE
    }
    if (captureMode || twoSided || oneSided || glow || scroll || reticle) {
        const int status = captureMode ? RunCapture(device, directory, log)
                           : glow      ? RunGlow(device, parameters)
                           : scroll    ? RunScroll(device)
                           : reticle   ? RunReticle(device)
                                       : RunTwoSided(device, twoSided);
        d3d8::MethodAt<d3d8::Release>(device, d3d8::kRelease)(device);
        d3d8::MethodAt<d3d8::Release>(d3d, d3d8::kRelease)(d3d);
        DestroyWindow(window);
        return status;
    }

    d3d8::Viewport viewport{0, 0, 320, 180, 0.0f, 1.0f};
    d3d8::Matrix projection{};
    projection.m[0][0] = 1.5f;
    projection.m[1][1] = 2.0f;
    projection.m[2][2] = projection.m[3][3] = 1.0f;
    if (FAILED(d3d8::MethodAt<d3d8::SetViewport>(device, d3d8::kSetViewport)(device, &viewport)) ||
        FAILED(d3d8::MethodAt<d3d8::SetTransform>(device, d3d8::kSetTransform)(device, d3d8::kProjection,
                                                                           &projection))) return 1;
    // The 70-degree gameplay lens on a 16:9 back buffer. The aspect fix works inside the engine's camera packet, so
    // the proxy submits the game's matrix unchanged.
    projection.m[0][0] = 1.428148f;
    projection.m[1][1] = 1.904197f;
    projection.m[2][3] = 1.0f;
    projection.m[3][3] = 0.0f;
    projection.m[3][2] = -0.1f;
    if (FAILED(d3d8::MethodAt<d3d8::SetTransform>(device, d3d8::kSetTransform)(device, d3d8::kProjection,
                                                                           &projection))) return 1;
    parameters.BackBufferWidth = 240;
    parameters.BackBufferHeight = 180;
    if (FAILED(d3d8::MethodAt<d3d8::Reset>(device, d3d8::kReset)(device, &parameters))) return 1;

    const auto present = d3d8::MethodAt<d3d8::Present>(device, d3d8::kPresent);
    const ULONGLONG start = GetTickCount64();
    const int count = active ? 31 : 2;
    for (int frame = 0; frame < count; ++frame) {
        if (FAILED(present(device, nullptr, nullptr, nullptr, nullptr))) return 1;
    }
    const ULONGLONG elapsed = GetTickCount64() - start;
    d3d8::MethodAt<d3d8::Release>(device, d3d8::kRelease)(device);
    d3d8::MethodAt<d3d8::Release>(d3d, d3d8::kRelease)(d3d);
    DestroyWindow(window);

    std::ifstream input(log);
    const std::string diagnostics((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    std::printf("%d frames in %llu ms\n", count, elapsed);
    if (!active) return diagnostics.empty() ? 0 : 1;
    return elapsed >= 920 && diagnostics.find("CreateDevice returned: 320x180") != std::string::npos &&
                   diagnostics.find("Projection: viewport=320x180 m11=1.500000 m22=2.000000") != std::string::npos &&
                   diagnostics.find("Projection: viewport=320x180 m11=1.428148 m22=1.904197") != std::string::npos &&
                   diagnostics.find("aspect: proportion correction enabled") != std::string::npos &&
                   diagnostics.find("menuscale: legacy setting ignored; using the native main-menu projection") !=
                       std::string::npos &&
                   diagnostics.find("Reset: 240x180") != std::string::npos &&
                   diagnostics.find("timer: unrecognized Direct3DCreate8 caller") != std::string::npos &&
                   diagnostics.find("framelimit: 30 FPS") != std::string::npos
               ? 0 : 1;
}
