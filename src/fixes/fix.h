#pragma once

#include <cstdint>
#include <windows.h>

#include "../common/d3d8_min.h"

namespace contracts {

struct FixContext {
    const wchar_t* iniPath;
    void (*log)(const char*, ...);

    int ReadDigit(const wchar_t* section, const wchar_t* key, int maximum, int fallback) const {
        wchar_t value[3]{};
        const DWORD length = GetPrivateProfileStringW(section, key, L"", value, ARRAYSIZE(value), iniPath);
        const int parsed = value[0] - L'0';
        return length == 1 && parsed >= 0 && parsed <= maximum ? parsed : fallback;
    }

    bool Enabled(const wchar_t* section) const { return ReadDigit(section, L"Enabled", 1, 0) == 1; }
};

struct Fix {
    const wchar_t* id;
    bool (*initialize)(const FixContext& context);
    void (*onPresent)(const FixContext& context, void* device, HWND window);
    // `caller` is the first return address outside the proxy and Windows compatibility shims.
    void (*onDirect3DCreate)(const FixContext& context, uintptr_t caller) = nullptr;
    void (*onBeforePresent)(const FixContext&, void* device, HWND window, unsigned width, unsigned height) = nullptr;
    void (*onBeforeReset)(void* device) = nullptr;
    // SetTransform(D3DTS_PROJECTION) with the active viewport and back buffer. Returns true if it changed `m`.
    bool (*onProjection)(d3d8::Matrix& m, const d3d8::Viewport& viewport, unsigned width, unsigned height) = nullptr;
    // Process exit, after the engine has shut down. File writes only.
    void (*onDetach)(const FixContext& context) = nullptr;
    // A draw with an identity world matrix and depth test ALWAYS, which is how the game draws its camera-space HUD
    // (the engine folds the view into the world matrix, so scene draws never have an identity one). Returns true and
    // sets `projection` to draw it with another lens; the submitted projection is restored after the draw.
    bool (*onOverlayDraw)(const d3d8::Matrix& current, unsigned width, unsigned height,
                          d3d8::Matrix& projection) = nullptr;
    // Around each DrawIndexedPrimitive of the game. Returns true if it changed device state for this draw;
    // onAfterIndexedDraw then restores it.
    bool (*onBeforeIndexedDraw)(void* device, UINT vertices, UINT primitives) = nullptr;
    void (*onAfterIndexedDraw)(void* device) = nullptr;
    // Before a single-level render-target texture is created. May change its size.
    void (*onCreateRenderTarget)(unsigned& width, unsigned& height, unsigned screenWidth,
                                 unsigned screenHeight) = nullptr;
    // After SetTransform(D3DTS_TEXTURE0).
    void (*onTextureTransform)(void* device, const d3d8::Matrix& m) = nullptr;
    // Before each DrawPrimitive of the game. Returns true to leave the draw out.
    bool (*onSkipPrimitive)(void* device) = nullptr;
    // CheckDeviceFormat for a plain texture (no usage flags). Returns true to report the format as not available.
    bool (*onRefuseTextureFormat)(DWORD format) = nullptr;
};

extern const Fix* const kFixes[];
extern const size_t kFixCount;

}  // namespace contracts
