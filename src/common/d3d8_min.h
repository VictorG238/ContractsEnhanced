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
constexpr DWORD kTexture0 = 16;
constexpr DWORD kWorld = 256;
constexpr int kSetRenderState = 50;
constexpr int kDrawPrimitive = 70;
constexpr int kDrawIndexedPrimitive = 71;
constexpr int kDrawPrimitiveUP = 72;
constexpr int kDrawIndexedPrimitiveUP = 73;
constexpr DWORD kUsageRenderTarget = 1;
constexpr DWORD kZFunc = 23;
constexpr DWORD kCmpLessEqual = 4, kCmpAlways = 8;

constexpr int kCheckDeviceFormat = 10;
constexpr HRESULT kNotAvailable = static_cast<HRESULT>(0x8876086aL);  // D3DERR_NOTAVAILABLE
// IDirect3DDevice8 slots used by the capture diagnostic.
constexpr int kGetDeviceCaps = 7;
constexpr int kCreateTexture = 20;
constexpr int kSetRenderTarget = 31;
constexpr int kGetRenderTarget = 32;
constexpr int kClear = 36;
constexpr int kGetTransform = 38;
constexpr int kGetViewport = 41;
constexpr int kGetRenderState = 51;
constexpr int kGetTexture = 60;
constexpr int kGetTextureStageState = 62;
constexpr int kSetTextureStageState = 63;
constexpr int kValidateDevice = 64;
constexpr int kGetVertexShader = 77;
constexpr int kGetStreamSource = 84;
constexpr int kGetIndices = 86;
constexpr int kGetPixelShader = 89;
constexpr int kGetPixelShaderFunction = 93;
// IDirect3DResource8 / IDirect3DBaseTexture8 / IDirect3DTexture8 / IDirect3DSurface8 slots.
constexpr int kResourceSetPrivateData = 4;
constexpr int kResourceGetPrivateData = 5;
constexpr int kResourceGetType = 10;
constexpr int kTextureGetLevelCount = 13;
constexpr int kTextureGetLevelDesc = 14;
constexpr int kTextureLockRect = 16;
constexpr int kTextureUnlockRect = 17;
constexpr int kSurfaceGetDesc = 8;
constexpr int kVertexBufferLock = 11;
constexpr int kVertexBufferUnlock = 12;
constexpr DWORD kResourceTexture = 3;
constexpr DWORD kResourceCubeTexture = 5;
constexpr size_t kCapsSize = 212;  // D3DCAPS8

struct SurfaceDesc {
    DWORD Format, Type, Usage, Pool;
    UINT Size;
    DWORD MultiSampleType;
    UINT Width, Height;
};

struct LockedRect {
    INT Pitch;
    void* pBits;
};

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
using CheckDeviceFormat = HRESULT (WINAPI*)(void*, UINT, DWORD, DWORD, DWORD, DWORD, DWORD);
using GetDeviceCaps = HRESULT (WINAPI*)(void*, void*);
using CreateTexture = HRESULT (WINAPI*)(void*, UINT, UINT, UINT, DWORD, DWORD, DWORD, void**);
using SetRenderTarget = HRESULT (WINAPI*)(void*, void*, void*);
using GetRenderTarget = HRESULT (WINAPI*)(void*, void**);
using Clear = HRESULT (WINAPI*)(void*, DWORD, const void*, DWORD, DWORD, float, DWORD);
using GetTransform = HRESULT (WINAPI*)(void*, DWORD, Matrix*);
using GetViewport = HRESULT (WINAPI*)(void*, Viewport*);
using GetRenderState = HRESULT (WINAPI*)(void*, DWORD, DWORD*);
using GetTexture = HRESULT (WINAPI*)(void*, DWORD, void**);
using GetTextureStageState = HRESULT (WINAPI*)(void*, DWORD, DWORD, DWORD*);
using ValidateDevice = HRESULT (WINAPI*)(void*, DWORD*);
using SetTextureStageState = HRESULT (WINAPI*)(void*, DWORD, DWORD, DWORD);
using GetShader = HRESULT (WINAPI*)(void*, DWORD*);
using GetShaderFunction = HRESULT (WINAPI*)(void*, DWORD, void*, DWORD*);
using GetStreamSource = HRESULT (WINAPI*)(void*, UINT, void**, UINT*);
using GetIndices = HRESULT (WINAPI*)(void*, void**, UINT*);
using LockBuffer = HRESULT (WINAPI*)(void*, UINT, UINT, BYTE**, DWORD);
using UnlockBuffer = HRESULT (WINAPI*)(void*);
using SetPrivateData = HRESULT (WINAPI*)(void*, REFGUID, const void*, DWORD, DWORD);
using GetPrivateData = HRESULT (WINAPI*)(void*, REFGUID, void*, DWORD*);
using GetType = DWORD (WINAPI*)(void*);
using GetLevelCount = DWORD (WINAPI*)(void*);
using GetLevelDesc = HRESULT (WINAPI*)(void*, UINT, SurfaceDesc*);
using LockRect = HRESULT (WINAPI*)(void*, UINT, LockedRect*, const RECT*, DWORD);
using UnlockRect = HRESULT (WINAPI*)(void*, UINT);
using GetSurfaceDesc = HRESULT (WINAPI*)(void*, SurfaceDesc*);

template <typename Method>
Method MethodAt(void* object, int index) {
    return reinterpret_cast<Method>((*static_cast<void***>(object))[index]);
}

}  // namespace d3d8
