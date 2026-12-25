#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <intrin.h>
#include <share.h>
#include <vector>

#include "../common/d3d8_min.h"
#include "../fixes/fix.h"
#include "../version.h"
#include "frame_capture.h"

extern "C" void* WINAPI Direct3DCreate8(UINT sdkVersion);

namespace {

INIT_ONCE g_init = INIT_ONCE_STATIC_INIT;
SRWLOCK g_hookLock = SRWLOCK_INIT;
SRWLOCK g_logLock = SRWLOCK_INIT;
d3d8::Create g_create = nullptr;
int g_logLevel = 0;
wchar_t g_iniPath[MAX_PATH]{};
wchar_t g_logPath[MAX_PATH]{};
std::vector<const contracts::Fix*> g_activeFixes;
bool g_hookPresent = false;
bool g_hookProjection = false;
bool g_hookOverlay = false;
bool g_hookIndexedDraw = false;
bool g_hookCreateTexture = false;
bool g_hookTextureTransform = false;
bool g_hookPrimitive = false;
bool g_hookFormats = false;
int64_t g_frequency = 0;
HMODULE g_self = nullptr;
void* g_exceptionHandler = nullptr;
volatile LONG g_exceptionsLogged = 0;
constexpr LONG kMaxExceptionLines = 24;

void Log(const char* format, ...) {
    if (!g_logLevel) return;
    AcquireSRWLockExclusive(&g_logLock);
    if (FILE* file = _wfsopen(g_logPath, L"a", _SH_DENYNO)) {
        fprintf(file, "[%llu] ", GetTickCount64());
        va_list args;
        va_start(args, format);
        vfprintf(file, format, args);
        va_end(args);
        fputc('\n', file);
        fclose(file);
    }
    ReleaseSRWLockExclusive(&g_logLock);
}

const contracts::FixContext g_context{g_iniPath, Log};

void DescribeCaller(void* address, char (&description)[64]) {
    HMODULE owner = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(address), &owner)) {
        sprintf_s(description, "%p", address);
        return;
    }
    const auto rva = reinterpret_cast<uintptr_t>(address) - reinterpret_cast<uintptr_t>(owner);
    if (owner == GetModuleHandleW(nullptr)) {
        sprintf_s(description, "exe+0x%zx", static_cast<size_t>(rva));
        return;
    }
    wchar_t path[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(owner, path, MAX_PATH);
    const wchar_t* name = length ? wcsrchr(path, L'\\') : nullptr;
    sprintf_s(description, "%ls+0x%zx", name ? name + 1 : L"?", static_cast<size_t>(rva));
}

// Windows application-compatibility shims (apphelp.dll, Ac*.dll) can interpose on d3d8.dll calls.
bool IsShimOrSelf(void* address) {
    HMODULE owner = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(address), &owner)) return false;
    if (owner == g_self) return true;
    wchar_t path[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(owner, path, MAX_PATH);
    if (!length || length >= MAX_PATH) return false;
    const wchar_t* slash = wcsrchr(path, L'\\');
    const wchar_t* name = slash ? slash + 1 : path;
    return _wcsicmp(name, L"apphelp.dll") == 0 || _wcsnicmp(name, L"Ac", 2) == 0;
}

// First return address outside the proxy and the shim layer, or the immediate caller.
void* ResolveCaller(void* immediate) {
    if (!IsShimOrSelf(immediate)) return immediate;
    void* frames[8]{};
    const USHORT count = RtlCaptureStackBackTrace(1, ARRAYSIZE(frames), frames, nullptr);
    for (USHORT i = 0; i < count; ++i)
        if (!IsShimOrSelf(frames[i])) return frames[i];
    return immediate;
}

bool InSomeModule(uintptr_t value) {
    HMODULE owner = nullptr;
    return value >= 0x10000 &&
           GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                              reinterpret_cast<LPCWSTR>(value), &owner);
}

// Observes the first exceptions of the process for load-crash diagnosis. Never handles them and never waits for
// the log lock.
LONG CALLBACK LogException(EXCEPTION_POINTERS* pointers) {
    const auto& record = *pointers->ExceptionRecord;
    const DWORD code = record.ExceptionCode;
    // Debugger output, thread naming and C++ throws are frequent and benign.
    if (code == 0x40010006 || code == 0x4001000A || code == 0x406D1388 || code == 0xE06D7363)
        return EXCEPTION_CONTINUE_SEARCH;
    if (InterlockedIncrement(&g_exceptionsLogged) > kMaxExceptionLines) return EXCEPTION_CONTINUE_SEARCH;
    if (!TryAcquireSRWLockExclusive(&g_logLock)) return EXCEPTION_CONTINUE_SEARCH;
    if (FILE* file = _wfsopen(g_logPath, L"a", _SH_DENYNO)) {
        char where[64]{};
        DescribeCaller(record.ExceptionAddress, where);
        const CONTEXT& registers = *pointers->ContextRecord;
        fprintf(file, "[%llu] exception 0x%08lx at %s thread %lu esp=0x%08lx info=0x%08lx 0x%08lx\n",
                GetTickCount64(), code, where, GetCurrentThreadId(), registers.Esp,
                static_cast<unsigned long>(record.NumberParameters > 0 ? record.ExceptionInformation[0] : 0),
                static_cast<unsigned long>(record.NumberParameters > 1 ? record.ExceptionInformation[1] : 0));
        unsigned shown = 0;
        for (unsigned i = 0; i < 64 && shown < 8; ++i) {
            uintptr_t value = 0;
            SIZE_T read = 0;
            if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(registers.Esp + 4 * i), &value,
                                   sizeof value, &read) || read != sizeof value) break;
            if (!InSomeModule(value)) continue;
            DescribeCaller(reinterpret_cast<void*>(value), where);
            fprintf(file, "    [esp+0x%03x] %s\n", 4 * i, where);
            ++shown;
        }
        fclose(file);
    }
    ReleaseSRWLockExclusive(&g_logLock);
    return EXCEPTION_CONTINUE_SEARCH;
}

bool SiblingPath(HMODULE module, const wchar_t* name, wchar_t (&path)[MAX_PATH]) {
    const DWORD size = GetModuleFileNameW(module, path, MAX_PATH);
    if (!size || size >= MAX_PATH) return false;
    wchar_t* slash = wcsrchr(path, L'\\');
    return slash && wcscpy_s(slash + 1, MAX_PATH - (slash + 1 - path), name) == 0;
}

BOOL CALLBACK Initialize(PINIT_ONCE, PVOID, PVOID*) {
    wchar_t system[MAX_PATH]{};
    const UINT size = GetSystemDirectoryW(system, MAX_PATH);
    if (!size || size >= MAX_PATH || wcscat_s(system, L"\\d3d8.dll")) return TRUE;

    HMODULE real = LoadLibraryExW(system, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!real) return TRUE;
    const auto create = reinterpret_cast<d3d8::Create>(GetProcAddress(real, "Direct3DCreate8"));
    if (!create || create == Direct3DCreate8) return TRUE;
    g_create = create;

    // COM tables can outlive a DLL reference held by the caller. Keep the hook code resident.
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                            reinterpret_cast<LPCWSTR>(&Initialize), &self) || self == real ||
        !SiblingPath(self, L"contracts-enhanced.ini", g_iniPath) ||
        !SiblingPath(self, L"contracts-enhanced.log", g_logPath)) return TRUE;
    g_self = self;

    g_logLevel = g_context.ReadDigit(L"log", L"Level", 2, 1);
    LARGE_INTEGER frequency{};
    if (g_logLevel == 2 && QueryPerformanceFrequency(&frequency)) g_frequency = frequency.QuadPart;

    Log("Contracts Enhanced " CONTRACTS_ENHANCED_VERSION " (D3D8)");
    if (g_logLevel) g_exceptionHandler = AddVectoredExceptionHandler(0, LogException);
    wchar_t directory[MAX_PATH]{};
    if (SiblingPath(self, L"", directory)) {
        if (wchar_t* slash = wcsrchr(directory, L'\\')) *slash = L'\0';
        framecap::Configure(g_iniPath, directory, Log);
    }
    const bool settings = g_context.Enabled(L"settings");
    g_activeFixes.reserve(contracts::kFixCount);
    for (size_t i = 0; i < contracts::kFixCount; ++i) {
        const auto* fix = contracts::kFixes[i];
        // The settings panel drives the frame limiter and the camera lens live.
        const bool drivenBySettings = wcscmp(fix->id, L"framelimit") == 0 || wcscmp(fix->id, L"aspect") == 0;
        const bool enabled = g_context.Enabled(fix->id) || (drivenBySettings && settings);
        const bool active = enabled && (!fix->initialize || fix->initialize(g_context));
        if (active) {
            g_activeFixes.push_back(fix);
            g_hookPresent |= fix->onPresent != nullptr || fix->onBeforePresent != nullptr;
            g_hookProjection |= fix->onProjection != nullptr;
            g_hookOverlay |= fix->onOverlayDraw != nullptr;
            g_hookIndexedDraw |= fix->onBeforeIndexedDraw != nullptr;
            g_hookCreateTexture |= fix->onCreateRenderTarget != nullptr;
            g_hookTextureTransform |= fix->onTextureTransform != nullptr;
            g_hookPrimitive |= fix->onSkipPrimitive != nullptr;
            g_hookFormats |= fix->onRefuseTextureFormat != nullptr;
        }
        Log("fix %ls: %s", fix->id, active ? "configured" : "inactive");
    }
    return TRUE;
}

// Patch only implementations whose original method matches the one already published for this hook.
// COM calls use the published method without taking the installation lock.
template <typename Method>
struct Hook {
    Method original = nullptr;

    void Install(void* object, int index, Method replacement, const char* name) {
        auto* slot = *static_cast<void***>(object) + index;
        auto* target = reinterpret_cast<void*>(replacement);
        AcquireSRWLockExclusive(&g_hookLock);
        auto* current = *slot;
        if (current != target) {
            DWORD previous = 0;
            if (!current || (original && current != reinterpret_cast<void*>(original))) {
                Log("%s: different method implementation, hook skipped", name);
            } else if (VirtualProtect(slot, sizeof *slot, PAGE_EXECUTE_READWRITE, &previous)) {
                if (!original) original = reinterpret_cast<Method>(current);
                if (InterlockedCompareExchangePointer(slot, target, current) != current)
                    Log("%s: method changed during installation", name);
                DWORD ignored = 0;
                if (!VirtualProtect(slot, sizeof *slot, previous, &ignored))
                    Log("%s: could not restore table page protection", name);
            } else {
                Log("%s: could not make table page writable", name);
            }
        }
        ReleaseSRWLockExclusive(&g_hookLock);
    }
};

Hook<d3d8::CreateDevice> g_createDevice;
Hook<d3d8::Reset> g_reset;
Hook<d3d8::Present> g_present;
Hook<d3d8::SetTransform> g_setTransform;
Hook<d3d8::SetViewport> g_setViewport;
Hook<d3d8::SetRenderState> g_setRenderState;
Hook<d3d8::DrawPrimitive> g_drawPrimitive;
Hook<d3d8::DrawIndexedPrimitive> g_drawIndexedPrimitive;
Hook<d3d8::DrawPrimitiveUP> g_drawPrimitiveUP;
Hook<d3d8::DrawIndexedPrimitiveUP> g_drawIndexedPrimitiveUP;
// Capture diagnostic only.
Hook<d3d8::CheckDeviceFormat> g_checkDeviceFormat;
Hook<d3d8::CreateTexture> g_createTexture;
Hook<d3d8::ValidateDevice> g_validateDevice;
Hook<d3d8::Clear> g_clear;
Hook<d3d8::SetRenderTarget> g_setRenderTarget;

constexpr d3d8::Matrix kIdentity = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};

struct RenderThread {
    void* device = nullptr;
    HWND window = nullptr;
    DWORD backBufferWidth = 0, backBufferHeight = 0;
    d3d8::Viewport viewport{};
    // Device state the overlay draw test needs; the defaults are the D3D8 ones after creation or Reset.
    d3d8::Matrix projection = kIdentity;  // as submitted to the runtime
    bool worldIdentity = true;
    DWORD zFunc = d3d8::kCmpLessEqual;
    int64_t sampledAt = 0;
    unsigned frames = 0;
    struct Projection {
        void* caller;
        DWORD width, height;
        float x, y;
    } fullProjections[24]{}, offscreenProjections[8]{};
    unsigned fullCount = 0, offscreenCount = 0;
};

thread_local RenderThread g_render;

void SetDevice(void* device, const d3d8::PresentParameters& parameters, HWND window) {
    g_render.device = device;
    g_render.window = parameters.hDeviceWindow ? parameters.hDeviceWindow : window;
    g_render.backBufferWidth = parameters.BackBufferWidth;
    g_render.backBufferHeight = parameters.BackBufferHeight;
    g_render.viewport = {0, 0, g_render.backBufferWidth, g_render.backBufferHeight, 0.0f, 1.0f};
    g_render.projection = kIdentity;
    g_render.worldIdentity = true;
    g_render.zFunc = d3d8::kCmpLessEqual;
    g_render.sampledAt = 0;
    g_render.frames = 0;
    g_render.fullCount = g_render.offscreenCount = 0;
}

void LogDevice(const char* method, const d3d8::PresentParameters& parameters, HRESULT result, void* caller) {
    char location[64]{};
    DescribeCaller(caller, location);
    Log("%s: %ux%u windowed=%d refresh=%u interval=0x%x caller=%s result=0x%08lx", method,
        parameters.BackBufferWidth, parameters.BackBufferHeight, parameters.Windowed,
        parameters.FullScreen_RefreshRateInHz, parameters.FullScreen_PresentationInterval, location, result);
}

void SamplePresent() {
    if (!g_frequency) return;
    LARGE_INTEGER time{};
    if (!QueryPerformanceCounter(&time)) return;
    if (g_render.sampledAt == 0) {
        g_render.sampledAt = time.QuadPart;
        return;
    }
    ++g_render.frames;
    const int64_t elapsed = time.QuadPart - g_render.sampledAt;
    if (elapsed < 2 * g_frequency) return;
    const double seconds = static_cast<double>(elapsed) / static_cast<double>(g_frequency);
    Log("Present: %.2f FPS (%u frames in %.3f s)", g_render.frames / seconds, g_render.frames, seconds);
    g_render.sampledAt = time.QuadPart;
    g_render.frames = 0;
}

HRESULT WINAPI Present(void* self, const RECT* source, const RECT* destination, HWND overrideWindow,
                       const RGNDATA* dirty) {
    const HWND window = overrideWindow ? overrideWindow : (g_render.device == self ? g_render.window : nullptr);
    if (g_render.device == self) {
        for (const auto* fix : g_activeFixes) {
            if (fix->onBeforePresent)
                fix->onBeforePresent(g_context, self, window, g_render.backBufferWidth, g_render.backBufferHeight);
        }
    }
    const HRESULT result = g_present.original(self, source, destination, overrideWindow, dirty);
    if (SUCCEEDED(result)) {
        for (const auto* fix : g_activeFixes) {
            if (fix->onPresent) fix->onPresent(g_context, self, window);
        }
        framecap::OnPresent(self, window);
        SamplePresent();
    }
    return result;
}

HRESULT WINAPI Reset(void* self, d3d8::PresentParameters* parameters) {
    framecap::Finish();
    for (const auto* fix : g_activeFixes) {
        if (fix->onBeforeReset) fix->onBeforeReset(self);
    }
    const HRESULT result = g_reset.original(self, parameters);
    if (parameters) {
        if (g_logLevel) LogDevice("Reset", *parameters, result, _ReturnAddress());
        if (SUCCEEDED(result)) SetDevice(self, *parameters, g_render.device == self ? g_render.window : nullptr);
    }
    return result;
}

HRESULT WINAPI SetViewport(void* self, const d3d8::Viewport* viewport) {
    const HRESULT result = g_setViewport.original(self, viewport);
    if (SUCCEEDED(result) && viewport) g_render.viewport = *viewport;
    return result;
}

HRESULT WINAPI SetTransform(void* self, DWORD state, const d3d8::Matrix* matrix) {
    d3d8::Matrix adjusted{};
    if (state == d3d8::kProjection && matrix && g_hookProjection && g_render.device == self) {
        adjusted = *matrix;
        bool changed = false;
        for (const auto* fix : g_activeFixes) {
            if (fix->onProjection)
                changed |= fix->onProjection(adjusted, g_render.viewport, g_render.backBufferWidth,
                                             g_render.backBufferHeight);
        }
        if (changed) matrix = &adjusted;
    }
    const HRESULT result = g_setTransform.original(self, state, matrix);
    if (SUCCEEDED(result) && matrix && g_render.device == self) {
        if (state == d3d8::kProjection) g_render.projection = *matrix;
        if (state == d3d8::kWorld) g_render.worldIdentity = std::memcmp(matrix, &kIdentity, sizeof kIdentity) == 0;
        if (state == d3d8::kTexture0 && g_hookTextureTransform) {
            for (const auto* fix : g_activeFixes) {
                if (fix->onTextureTransform) fix->onTextureTransform(self, *matrix);
            }
        }
    }
    if (SUCCEEDED(result) && state == d3d8::kProjection && matrix && g_logLevel == 2) {
        auto* caller = _ReturnAddress();
        const auto& viewport = g_render.viewport;
        const bool full = viewport.Width == g_render.backBufferWidth && viewport.Height == g_render.backBufferHeight;
        auto* samples = full ? g_render.fullProjections : g_render.offscreenProjections;
        auto& count = full ? g_render.fullCount : g_render.offscreenCount;
        const auto limit = full ? ARRAYSIZE(g_render.fullProjections) : ARRAYSIZE(g_render.offscreenProjections);
        if (count >= limit) return result;
        const float x = matrix->m[0][0], y = matrix->m[1][1];
        for (unsigned i = 0; i < count; ++i) {
            const auto& previous = samples[i];
            if (previous.caller == caller && previous.width == viewport.Width && previous.height == viewport.Height &&
                previous.x == x && previous.y == y) return result;
        }
        samples[count++] = {caller, viewport.Width, viewport.Height, x, y};
        char location[64]{};
        DescribeCaller(caller, location);
        Log("Projection: viewport=%lux%lu m11=%.6f m22=%.6f m33=%.6f m43=%.6f caller=%s", viewport.Width,
            viewport.Height, x, y, matrix->m[2][2], matrix->m[3][2], location);
    }
    return result;
}

HRESULT WINAPI SetRenderState(void* self, DWORD state, DWORD value) {
    const HRESULT result = g_setRenderState.original(self, state, value);
    if (SUCCEEDED(result) && state == d3d8::kZFunc && g_render.device == self) g_render.zFunc = value;
    return result;
}

// Swaps in a fix's projection for an overlay draw. Returns true if the submitted projection must be restored.
bool BeginOverlayDraw(void* self) {
    if (g_render.device != self || !g_render.worldIdentity || g_render.zFunc != d3d8::kCmpAlways) return false;
    for (const auto* fix : g_activeFixes) {
        d3d8::Matrix projection{};
        if (fix->onOverlayDraw &&
            fix->onOverlayDraw(g_render.projection, g_render.backBufferWidth, g_render.backBufferHeight, projection))
            return SUCCEEDED(g_setTransform.original(self, d3d8::kProjection, &projection));
    }
    return false;
}

void EndOverlayDraw(void* self, bool swapped) {
    if (swapped) g_setTransform.original(self, d3d8::kProjection, &g_render.projection);
}

HRESULT WINAPI DrawPrimitive(void* self, DWORD type, UINT start, UINT count) {
    if (g_hookPrimitive) {
        for (const auto* fix : g_activeFixes) {
            if (fix->onSkipPrimitive && fix->onSkipPrimitive(self)) return S_OK;
        }
    }
    framecap::OnDraw(self, "DP", type, count, 0, start, 0);
    const bool swapped = BeginOverlayDraw(self);
    const HRESULT result = g_drawPrimitive.original(self, type, start, count);
    EndOverlayDraw(self, swapped);
    return result;
}

HRESULT WINAPI DrawIndexedPrimitive(void* self, DWORD type, UINT minIndex, UINT vertices, UINT start, UINT count) {
    const contracts::Fix* changed = nullptr;
    if (g_hookIndexedDraw) {
        for (const auto* fix : g_activeFixes) {
            if (!fix->onBeforeIndexedDraw || !fix->onBeforeIndexedDraw(self, vertices, count)) continue;
            changed = fix;
            break;
        }
    }
    framecap::OnDraw(self, "DIP", type, count, vertices, minIndex, 0);  // records the states the draw really uses
    const bool swapped = BeginOverlayDraw(self);
    const HRESULT result = g_drawIndexedPrimitive.original(self, type, minIndex, vertices, start, count);
    EndOverlayDraw(self, swapped);
    if (changed) changed->onAfterIndexedDraw(self);
    return result;
}

HRESULT WINAPI DrawPrimitiveUP(void* self, DWORD type, UINT count, const void* data, UINT stride) {
    framecap::OnDraw(self, "DPUP", type, count, 0, 0, stride);
    const bool swapped = BeginOverlayDraw(self);
    const HRESULT result = g_drawPrimitiveUP.original(self, type, count, data, stride);
    EndOverlayDraw(self, swapped);
    return result;
}

HRESULT WINAPI DrawIndexedPrimitiveUP(void* self, DWORD type, UINT minIndex, UINT vertices, UINT count,
                                      const void* indices, DWORD format, const void* data, UINT stride) {
    framecap::OnDraw(self, "DIPUP", type, count, vertices, 0, stride);
    const bool swapped = BeginOverlayDraw(self);
    const HRESULT result =
        g_drawIndexedPrimitiveUP.original(self, type, minIndex, vertices, count, indices, format, data, stride);
    EndOverlayDraw(self, swapped);
    return result;
}

HRESULT WINAPI CheckDeviceFormat(void* self, UINT adapter, DWORD type, DWORD adapterFormat, DWORD usage,
                                  DWORD resourceType, DWORD format) {
    HRESULT result = g_checkDeviceFormat.original(self, adapter, type, adapterFormat, usage, resourceType, format);
    if (g_hookFormats && usage == 0 && resourceType == d3d8::kResourceTexture) {
        for (const auto* fix : g_activeFixes) {
            if (fix->onRefuseTextureFormat && fix->onRefuseTextureFormat(format)) result = d3d8::kNotAvailable;
        }
    }
    framecap::OnCheckDeviceFormat(adapterFormat, usage, resourceType, format, result);
    return result;
}

HRESULT WINAPI CreateTexture(void* self, UINT width, UINT height, UINT levels, DWORD usage, DWORD format, DWORD pool,
                             void** texture) {
    if (g_hookCreateTexture && usage == d3d8::kUsageRenderTarget && levels == 1 && self == g_render.device) {
        for (const auto* fix : g_activeFixes) {
            if (fix->onCreateRenderTarget)
                fix->onCreateRenderTarget(width, height, g_render.backBufferWidth, g_render.backBufferHeight);
        }
    }
    const HRESULT result = g_createTexture.original(self, width, height, levels, usage, format, pool, texture);
    framecap::OnCreateTexture(width, height, levels, usage, format, pool, result);
    return result;
}

HRESULT WINAPI ValidateDevice(void* self, DWORD* passes) {
    const HRESULT result = g_validateDevice.original(self, passes);
    framecap::OnValidateDevice(self, result, passes ? *passes : 0, _ReturnAddress());
    return result;
}

HRESULT WINAPI Clear(void* self, DWORD count, const void* rects, DWORD flags, DWORD color, float z, DWORD stencil) {
    framecap::OnClear(self, count, flags, color, z, stencil);
    return g_clear.original(self, count, rects, flags, color, z, stencil);
}

HRESULT WINAPI SetRenderTarget(void* self, void* target, void* depth) {
    const HRESULT result = g_setRenderTarget.original(self, target, depth);
    framecap::OnSetRenderTarget(self, target, depth, result);
    return result;
}

HRESULT WINAPI CreateDevice(void* self, UINT adapter, DWORD type, HWND focus, DWORD flags,
                             d3d8::PresentParameters* parameters, void** output) {
    const auto request = parameters ? *parameters : d3d8::PresentParameters{};
    const HRESULT result = g_createDevice.original(self, adapter, type, focus, flags, parameters, output);
    if (g_logLevel) LogDevice("CreateDevice requested", request, result, _ReturnAddress());
    if (SUCCEEDED(result) && output && *output) {
        void* device = *output;
        if (parameters) {
            SetDevice(device, *parameters, focus);
            if (g_logLevel) LogDevice("CreateDevice returned", *parameters, result, _ReturnAddress());
        }
        const bool capture = framecap::Enabled();
        if (capture) {
            framecap::OnDeviceCreated(device, flags, request.AutoDepthStencilFormat, request.EnableAutoDepthStencil,
                                      request.BackBufferFormat);
            g_validateDevice.Install(device, d3d8::kValidateDevice, ValidateDevice, "ValidateDevice");
            g_clear.Install(device, d3d8::kClear, Clear, "Clear");
            g_setRenderTarget.Install(device, d3d8::kSetRenderTarget, SetRenderTarget, "SetRenderTarget");
        }
        if (g_hookCreateTexture || capture)
            g_createTexture.Install(device, d3d8::kCreateTexture, CreateTexture, "CreateTexture");
        if (g_hookPresent || g_hookProjection || g_hookOverlay || g_hookCreateTexture || g_logLevel == 2 || capture) {
            g_reset.Install(device, d3d8::kReset, Reset, "Reset");
            g_present.Install(device, d3d8::kPresent, Present, "Present");
        }
        if (g_logLevel == 2 || g_hookProjection || g_hookOverlay || g_hookTextureTransform)
            g_setTransform.Install(device, d3d8::kSetTransform, SetTransform, "SetTransform");
        if (g_logLevel == 2 || g_hookProjection || g_hookOverlay) {
            g_setViewport.Install(device, d3d8::kSetViewport, SetViewport, "SetViewport");
        }
        if (g_hookOverlay) g_setRenderState.Install(device, d3d8::kSetRenderState, SetRenderState, "SetRenderState");
        if (g_hookOverlay || g_hookIndexedDraw || capture)
            g_drawIndexedPrimitive.Install(device, d3d8::kDrawIndexedPrimitive, DrawIndexedPrimitive,
                                           "DrawIndexedPrimitive");
        if (g_hookOverlay || g_hookPrimitive || capture)
            g_drawPrimitive.Install(device, d3d8::kDrawPrimitive, DrawPrimitive, "DrawPrimitive");
        if (g_hookOverlay || capture) {
            g_drawPrimitiveUP.Install(device, d3d8::kDrawPrimitiveUP, DrawPrimitiveUP, "DrawPrimitiveUP");
            g_drawIndexedPrimitiveUP.Install(device, d3d8::kDrawIndexedPrimitiveUP, DrawIndexedPrimitiveUP,
                                             "DrawIndexedPrimitiveUP");
        }
    }
    return result;
}

}  // namespace

extern "C" void* WINAPI Direct3DCreate8(UINT sdkVersion) {
    InitOnceExecuteOnce(&g_init, Initialize, nullptr, nullptr);
    if (!g_create) return nullptr;
    void* d3d = g_create(sdkVersion);
    void* immediate = _ReturnAddress();
    void* caller = ResolveCaller(immediate);
    if (g_logLevel) {
        char location[64]{};
        DescribeCaller(caller, location);
        if (caller != immediate) {
            char via[64]{};
            DescribeCaller(immediate, via);
            Log("Direct3DCreate8: SDK=%u result=%p caller=%s via %s", sdkVersion, d3d, location, via);
        } else {
            Log("Direct3DCreate8: SDK=%u result=%p caller=%s", sdkVersion, d3d, location);
        }
    }
    if (d3d) {
        for (const auto* fix : g_activeFixes) {
            if (fix->onDirect3DCreate) fix->onDirect3DCreate(g_context, reinterpret_cast<uintptr_t>(caller));
        }
        if (g_logLevel || g_hookPresent || g_hookProjection || g_hookOverlay || g_hookIndexedDraw ||
            g_hookCreateTexture || g_hookTextureTransform || g_hookPrimitive || framecap::Enabled())
            g_createDevice.Install(d3d, d3d8::kCreateDevice, CreateDevice, "CreateDevice");
        if (g_hookFormats || framecap::Enabled())
            g_checkDeviceFormat.Install(d3d, d3d8::kCheckDeviceFormat, CheckDeviceFormat, "CheckDeviceFormat");
    }
    return d3d;
}

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID reserved) {
    // A non-null reserved pointer means process exit: the engine has already shut down.
    if (reason == DLL_PROCESS_DETACH && reserved) {
        for (const auto* fix : g_activeFixes) {
            if (fix->onDetach) fix->onDetach(g_context);
        }
    }
    return TRUE;
}
