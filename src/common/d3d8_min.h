// Direct3D 8 ABI subset. Layout and slot order follow the public D3D8 headers.
#pragma once

#include <windows.h>

namespace d3d8 {

constexpr int kRelease = 2;
constexpr int kGetAdapterDisplayMode = 8;
constexpr int kCreateDevice = 15;
constexpr int kReset = 14;
constexpr int kPresent = 15;
constexpr int kSetTransform = 37;
constexpr int kSetViewport = 40;
constexpr DWORD kProjection = 3;
constexpr DWORD kWorld = 256;
constexpr int kSetRenderState = 50;
constexpr int kDrawPrimitive = 70;
constexpr int kDrawIndexedPrimitive = 71;
constexpr int kDrawPrimitiveUP = 72;
constexpr int kDrawIndexedPrimitiveUP = 73;
constexpr DWORD kZFunc = 23;
constexpr DWORD kCmpLessEqual = 4, kCmpAlways = 8;

struct PresentParameters {
    UINT BackBufferWidth;
    UINT BackBufferHeight;
    DWORD BackBufferFormat;
    UINT BackBufferCount;
    DWORD MultiSampleType;
    DWORD SwapEffect;
    HWND hDeviceWindow;
    BOOL Windowed;
    BOOL EnableAutoDepthStencil;
    DWORD AutoDepthStencilFormat;
    DWORD Flags;
    UINT FullScreen_RefreshRateInHz;
    UINT FullScreen_PresentationInterval;
};
static_assert(sizeof(PresentParameters) == 52, "D3D8 presentation parameters layout");

struct Viewport {
    DWORD X, Y, Width, Height;
    float MinZ, MaxZ;
};

struct Matrix {
    float m[4][4];
};

struct DisplayMode {
    UINT Width, Height, RefreshRate;
    DWORD Format;
};

using Create = void* (WINAPI*)(UINT);
using GetAdapterDisplayMode = HRESULT (WINAPI*)(void*, UINT, DisplayMode*);
using CreateDevice = HRESULT (WINAPI*)(void*, UINT, DWORD, HWND, DWORD, PresentParameters*, void**);
using Reset = HRESULT (WINAPI*)(void*, PresentParameters*);
using Present = HRESULT (WINAPI*)(void*, const RECT*, const RECT*, HWND, const RGNDATA*);
using SetTransform = HRESULT (WINAPI*)(void*, DWORD, const Matrix*);
using SetViewport = HRESULT (WINAPI*)(void*, const Viewport*);
using Release = ULONG (WINAPI*)(void*);
using SetRenderState = HRESULT (WINAPI*)(void*, DWORD, DWORD);
using DrawPrimitive = HRESULT (WINAPI*)(void*, DWORD, UINT, UINT);
using DrawIndexedPrimitive = HRESULT (WINAPI*)(void*, DWORD, UINT, UINT, UINT, UINT);
using DrawPrimitiveUP = HRESULT (WINAPI*)(void*, DWORD, UINT, const void*, UINT);
using DrawIndexedPrimitiveUP = HRESULT (WINAPI*)(void*, DWORD, UINT, UINT, UINT, const void*, DWORD, const void*,
                                                 UINT);

template <typename Method>
Method MethodAt(void* object, int index) {
    return reinterpret_cast<Method>((*static_cast<void***>(object))[index]);
}

}  // namespace d3d8
