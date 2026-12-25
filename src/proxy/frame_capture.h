// Diagnostic frame capture and device-capability log for rendering research. Enabled by `[capture] Enabled=1`;
// otherwise every entry point is a no-op and the proxy installs none of the capture hooks.
#pragma once

#include <windows.h>

namespace framecap {

using LogFunction = void (*)(const char*, ...);

// Reads `[capture]` from the INI. `directory` receives the capture folders.
void Configure(const wchar_t* iniPath, const wchar_t* directory, LogFunction log);
bool Enabled();

// Device diagnostics.
void OnDeviceCreated(void* device, DWORD behaviorFlags, DWORD depthFormat, BOOL autoDepth, DWORD backBufferFormat);
void OnCheckDeviceFormat(DWORD adapterFormat, DWORD usage, DWORD resourceType, DWORD format, HRESULT result);
void OnCreateTexture(UINT width, UINT height, UINT levels, DWORD usage, DWORD format, DWORD pool, HRESULT result);
void OnValidateDevice(void* device, HRESULT result, DWORD passes, void* caller);

// Frame capture. OnPresent ends a capture in progress and starts one when F11 (or `Key`) was pressed or the
// present count reaches `AtPresent`.
void OnPresent(void* device, HWND window);
bool Capturing(void* device);
// `first` is the first vertex of the draw in its vertex buffer, before the index buffer's base.
void OnDraw(void* device, const char* call, DWORD type, UINT primitives, UINT vertices, UINT first, UINT upStride);
void OnClear(void* device, DWORD rects, DWORD flags, DWORD color, float z, DWORD stencil);
void OnSetRenderTarget(void* device, void* target, void* depth, HRESULT result);
// Ends a capture in progress, for example before a device Reset.
void Finish();

}  // namespace framecap
