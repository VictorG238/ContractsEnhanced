#include "frame_capture.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <set>
#include <share.h>
#include <string>
#include <tuple>
#include <vector>

#include "../common/capture_format.h"
#include "../common/d3d8_min.h"

namespace framecap {
namespace {

constexpr DWORD kStages = 4;
constexpr unsigned kMaxDraws = 20000;
constexpr unsigned kMaxLoggedDiagnostics = 128;
constexpr UINT kDumpSize = 256;  // textures are dumped at the first mip level that fits this size
constexpr DWORD kLockReadOnly = 0x10;
constexpr DWORD kTopDisable = 1;
constexpr DWORD kTextureTransformFlags = 24;

bool g_enabled = false;
LogFunction g_log = nullptr;
wchar_t g_directory[MAX_PATH]{};
int g_key = VK_F11;
unsigned g_atPresent = 0;
bool g_logVertices = false;
unsigned g_presents = 0;
bool g_keyDown = false;

std::set<std::tuple<DWORD, DWORD, DWORD, HRESULT>> g_formatChecks;
std::set<std::tuple<DWORD, DWORD, DWORD, HRESULT>> g_textureKinds;
std::set<std::string> g_validations;

struct Capture {
    void* device = nullptr;
    FILE* file = nullptr;
    wchar_t folder[MAX_PATH]{};
    unsigned draws = 0, events = 0, dumped = 0;
    bool first = true;
    uint32_t renderStates[capture::kMaxStates]{};
    uint32_t stageStates[kStages][capture::kMaxStates]{};
    bool stageShown[kStages]{};
    void* textures[kStages]{};
    DWORD vertexShader = 0, pixelShader = 0;
    UINT stride = 0;
    void* renderTarget = nullptr;
    d3d8::Viewport viewport{};
    d3d8::Matrix projection{}, world{};
    std::set<void*> seenTextures;
} g_capture;

template <typename Method>
Method Slot(void* object, int index) {
    return d3d8::MethodAt<Method>(object, index);
}

void Release(void* object) {
    if (object) Slot<d3d8::Release>(object, d3d8::kRelease)(object);
}

void Write(const std::string& line) {
    if (!g_capture.file) return;
    fputs(line.c_str(), g_capture.file);
    fputc('\n', g_capture.file);
}

std::string Hex(const void* pointer) {
    char text[16];
    std::snprintf(text, sizeof text, "%p", pointer);
    return text;
}

std::string Describe(const d3d8::SurfaceDesc& desc) {
    char text[96];
    std::snprintf(text, sizeof text, "%ux%u %s usage=0x%lx pool=%lu", desc.Width, desc.Height,
                  capture::FormatName(desc.Format).c_str(), desc.Usage, desc.Pool);
    return text;
}

// Writes `texture` as a PNG at the first mip level no larger than kDumpSize. Default-pool textures cannot be
// locked and are only described.
void DumpTexture(void* texture) {
    if (!g_capture.seenTextures.insert(texture).second) return;
    if (Slot<d3d8::GetType>(texture, d3d8::kResourceGetType)(texture) != d3d8::kResourceTexture) return;
    const DWORD levels = Slot<d3d8::GetLevelCount>(texture, d3d8::kTextureGetLevelCount)(texture);
    d3d8::SurfaceDesc desc{};
    UINT level = 0;
    for (; level < levels; ++level) {
        if (FAILED(Slot<d3d8::GetLevelDesc>(texture, d3d8::kTextureGetLevelDesc)(texture, level, &desc))) return;
        if ((desc.Width <= kDumpSize && desc.Height <= kDumpSize) || level + 1 == levels) break;
    }
    if (desc.Pool == 0 || level >= levels) return;
    d3d8::LockedRect locked{};
    if (FAILED(Slot<d3d8::LockRect>(texture, d3d8::kTextureLockRect)(texture, level, &locked, nullptr,
                                                                       kLockReadOnly))) return;
    std::vector<uint8_t> rgba;
    const bool decoded = locked.pBits && locked.Pitch > 0 &&
                         capture::DecodeToRgba(desc.Format, static_cast<const uint8_t*>(locked.pBits),
                                               static_cast<size_t>(locked.Pitch), desc.Width, desc.Height, rgba);
    Slot<d3d8::UnlockRect>(texture, d3d8::kTextureUnlockRect)(texture, level);
    if (!decoded) return;
    const auto png = capture::EncodePng(rgba.data(), desc.Width, desc.Height);
    wchar_t path[MAX_PATH];
    if (swprintf_s(path, L"%ls\\tex-%p.png", g_capture.folder, texture) < 0) return;
    if (FILE* file = _wfsopen(path, L"wb", _SH_DENYWR)) {
        fwrite(png.data(), 1, png.size(), file);
        fclose(file);
        ++g_capture.dumped;
    }
}

std::string TextureLine(DWORD stage, void* texture) {
    std::string line = " t" + std::to_string(stage) + "=" + Hex(texture);
    if (!texture) return line;
    const DWORD type = Slot<d3d8::GetType>(texture, d3d8::kResourceGetType)(texture);
    d3d8::SurfaceDesc desc{};
    if ((type == d3d8::kResourceTexture || type == d3d8::kResourceCubeTexture) &&
        SUCCEEDED(Slot<d3d8::GetLevelDesc>(texture, d3d8::kTextureGetLevelDesc)(texture, 0, &desc))) {
        const DWORD levels = Slot<d3d8::GetLevelCount>(texture, d3d8::kTextureGetLevelCount)(texture);
        line += "(" + std::string(type == d3d8::kResourceCubeTexture ? "cube " : "") + Describe(desc) +
                " levels=" + std::to_string(levels) + ")";
    } else {
        line += "(type " + std::to_string(type) + ")";
    }
    return line;
}

void BeginCapture(void* device) {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    wchar_t root[MAX_PATH];
    if (swprintf_s(root, L"%ls\\contracts-enhanced-capture", g_directory) < 0) return;
    CreateDirectoryW(root, nullptr);
    if (swprintf_s(g_capture.folder, L"%ls\\frame-%04u%02u%02u-%02u%02u%02u-%03u", root, now.wYear, now.wMonth,
                   now.wDay, now.wHour, now.wMinute, now.wSecond, now.wMilliseconds) < 0) return;
    if (!CreateDirectoryW(g_capture.folder, nullptr)) return;
    wchar_t path[MAX_PATH];
    if (swprintf_s(path, L"%ls\\frame.txt", g_capture.folder) < 0) return;
    g_capture.file = _wfsopen(path, L"w", _SH_DENYWR);
    if (!g_capture.file) return;
    g_capture.device = device;
    g_capture.draws = g_capture.events = g_capture.dumped = 0;
    g_capture.first = true;
    g_capture.seenTextures.clear();
    std::fprintf(g_capture.file, "Contracts Enhanced frame capture, present %u. Draws list the states that changed "
                                 "since the previous draw; the first draw lists all of them.\n", g_presents);
}

// The first vertices' diffuse colours and texture coordinates, and stage 0's texture matrix while it is in use.
void WriteVertices(void* device, const char* call, DWORD fvf, UINT stride, UINT first, UINT vertices) {
    std::string line = "    vtx";
    char text[128];
    DWORD transform = 0;
    d3d8::Matrix matrix{};
    if (SUCCEEDED(Slot<d3d8::GetTextureStageState>(device, d3d8::kGetTextureStageState)(
            device, 0, kTextureTransformFlags, &transform)) && transform &&
        SUCCEEDED(Slot<d3d8::GetTransform>(device, d3d8::kGetTransform)(device, d3d8::kTexture0, &matrix))) {
        std::snprintf(text, sizeof text, " texm=(%g,%g; %g,%g; %g,%g; %g,%g)", matrix.m[0][0], matrix.m[0][1],
                      matrix.m[1][0], matrix.m[1][1], matrix.m[2][0], matrix.m[2][1], matrix.m[3][0], matrix.m[3][1]);
        line += text;
    }
    const int diffuse = (fvf & 1) ? -1 : capture::DiffuseOffset(fvf);
    const UINT textures = (fvf >> 8) & 0xf;
    void* buffer = nullptr;
    UINT unused = 0;
    if (diffuse >= 0 && stride && std::strcmp(call, "DIP") == 0 &&
        SUCCEEDED(Slot<d3d8::GetStreamSource>(device, d3d8::kGetStreamSource)(device, 0, &buffer, &unused)) && buffer) {
        void* indices = nullptr;
        UINT base = 0;
        if (SUCCEEDED(Slot<d3d8::GetIndices>(device, d3d8::kGetIndices)(device, &indices, &base))) Release(indices);
        const UINT count = vertices < 8 ? vertices : 8;
        BYTE* data = nullptr;
        if (SUCCEEDED(Slot<d3d8::LockBuffer>(buffer, d3d8::kVertexBufferLock)(buffer, (base + first) * stride,
                                                                               count * stride, &data, kLockReadOnly)) &&
            data) {
            for (UINT i = 0; i < count; ++i) {
                const BYTE* vertex = data + i * stride;
                DWORD color = 0;
                std::memcpy(&color, vertex + diffuse, sizeof color);
                std::snprintf(text, sizeof text, " %08lx", color);
                line += text;
                float uv[2]{};
                const UINT offset = diffuse + 4 + (fvf & 0x080 ? 4 : 0);
                if (textures && offset + sizeof uv <= stride) {
                    std::memcpy(uv, vertex + offset, sizeof uv);
                    std::snprintf(text, sizeof text, "@%.2f,%.2f", uv[0], uv[1]);
                    line += text;
                }
            }
            Slot<d3d8::UnlockBuffer>(buffer, d3d8::kVertexBufferUnlock)(buffer);
        }
        Release(buffer);
    }
    if (line.size() > 7) Write(line);
}

}  // namespace

void Configure(const wchar_t* iniPath, const wchar_t* directory, LogFunction log) {
    g_log = log;
    g_enabled = GetPrivateProfileIntW(L"capture", L"Enabled", 0, iniPath) == 1;
    const UINT key = GetPrivateProfileIntW(L"capture", L"Key", VK_F11, iniPath);
    g_key = key > 0 && key < 256 ? static_cast<int>(key) : VK_F11;
    g_atPresent = GetPrivateProfileIntW(L"capture", L"AtPresent", 0, iniPath);
    g_logVertices = GetPrivateProfileIntW(L"capture", L"Vertices", 0, iniPath) == 1;
    wcscpy_s(g_directory, directory);
    if (g_enabled && g_log)
        g_log("capture: enabled, key 0x%02x, automatic capture at present %u", g_key, g_atPresent);
}

bool Enabled() { return g_enabled; }

void OnDeviceCreated(void* device, DWORD behaviorFlags, DWORD depthFormat, BOOL autoDepth, DWORD backBufferFormat) {
    if (!g_enabled || !g_log) return;
    g_log("capture: device flags=0x%lx back buffer %s depth %s (auto=%d)", behaviorFlags,
          capture::FormatName(backBufferFormat).c_str(), capture::FormatName(depthFormat).c_str(), autoDepth);
    static const char* const kNames[] = {
        "DeviceType", "AdapterOrdinal", "Caps", "Caps2", "Caps3", "PresentationIntervals", "CursorCaps", "DevCaps",
        "PrimitiveMiscCaps", "RasterCaps", "ZCmpCaps", "SrcBlendCaps", "DestBlendCaps", "AlphaCmpCaps", "ShadeCaps",
        "TextureCaps", "TextureFilterCaps", "CubeTextureFilterCaps", "VolumeTextureFilterCaps", "TextureAddressCaps",
        "VolumeTextureAddressCaps", "LineCaps", "MaxTextureWidth", "MaxTextureHeight", "MaxVolumeExtent",
        "MaxTextureRepeat", "MaxTextureAspectRatio", "MaxAnisotropy", "MaxVertexW", "GuardBandLeft", "GuardBandTop",
        "GuardBandRight", "GuardBandBottom", "ExtentsAdjust", "StencilCaps", "FVFCaps", "TextureOpCaps",
        "MaxTextureBlendStages", "MaxSimultaneousTextures", "VertexProcessingCaps", "MaxActiveLights",
        "MaxUserClipPlanes", "MaxVertexBlendMatrices", "MaxVertexBlendMatrixIndex", "MaxPointSize",
        "MaxPrimitiveCount", "MaxVertexIndex", "MaxStreams", "MaxStreamStride", "VertexShaderVersion",
        "MaxVertexShaderConst", "PixelShaderVersion", "MaxPixelShaderValue"};
    static_assert(sizeof kNames / sizeof kNames[0] * 4 == d3d8::kCapsSize, "D3DCAPS8 field count");
    DWORD caps[d3d8::kCapsSize / 4]{};
    if (FAILED(Slot<d3d8::GetDeviceCaps>(device, d3d8::kGetDeviceCaps)(device, caps))) {
        g_log("capture: GetDeviceCaps failed");
        return;
    }
    std::string line;
    for (size_t i = 0; i < ARRAYSIZE(caps); ++i) {
        char field[64];
        std::snprintf(field, sizeof field, " %s=0x%lx", kNames[i], caps[i]);
        line += field;
        if (i % 6 == 5 || i + 1 == ARRAYSIZE(caps)) {
            g_log("capture: caps%s", line.c_str());
            line.clear();
        }
    }
}

void OnCheckDeviceFormat(DWORD adapterFormat, DWORD usage, DWORD resourceType, DWORD format, HRESULT result) {
    if (!g_enabled || !g_log || g_formatChecks.size() >= kMaxLoggedDiagnostics ||
        !g_formatChecks.insert({usage, resourceType, format, result}).second) return;
    g_log("capture: CheckDeviceFormat adapter=%s usage=0x%lx resource=%lu format=%s result=0x%08lx",
          capture::FormatName(adapterFormat).c_str(), usage, resourceType, capture::FormatName(format).c_str(), result);
}

void OnCreateTexture(UINT width, UINT height, UINT levels, DWORD usage, DWORD format, DWORD pool, HRESULT result) {
    if (!g_enabled || !g_log) return;
    // Every failure, and the first texture of each format, usage and pool.
    const bool first = g_textureKinds.size() < kMaxLoggedDiagnostics &&
                       g_textureKinds.insert({format, usage, pool, SUCCEEDED(result) ? 0 : result}).second;
    if (!first && SUCCEEDED(result)) return;
    g_log("capture: CreateTexture %ux%u levels=%u usage=0x%lx format=%s pool=%lu result=0x%08lx", width, height,
          levels, usage, capture::FormatName(format).c_str(), pool, result);
}

void OnValidateDevice(void* device, HRESULT result, DWORD passes, void* caller) {
    if (!g_enabled || !g_log) return;
    std::string stages;
    for (DWORD stage = 0; stage < kStages; ++stage) {
        uint32_t values[6]{};
        bool known[6]{};
        for (size_t i = 0; i < 6; ++i) {
            DWORD value = 0;
            known[i] = SUCCEEDED(Slot<d3d8::GetTextureStageState>(device, d3d8::kGetTextureStageState)(
                device, stage, capture::kStageStates[i].id, &value));
            values[i] = value;
        }
        void* texture = nullptr;
        Slot<d3d8::GetTexture>(device, d3d8::kGetTexture)(device, stage, &texture);
        stages += " [" + std::to_string(stage);
        capture::AppendChanges(stages, capture::kStageStates, 6, values, values, known, true);
        stages += TextureLine(stage, texture) + "]";
        Release(texture);
        if (known[0] && values[0] == kTopDisable) break;
    }
    char head[64];
    std::snprintf(head, sizeof head, "result=0x%08lx passes=%lu", result, passes);
    if (g_validations.size() >= kMaxLoggedDiagnostics || !g_validations.insert(head + stages).second) return;
    char where[32];
    std::snprintf(where, sizeof where, "%p", caller);
    g_log("capture: ValidateDevice %s caller=%s%s", head, where, stages.c_str());
}

void OnPresent(void* device, HWND window) {
    if (!g_enabled) return;
    ++g_presents;
    if (g_capture.file && g_capture.device == device) Finish();
    const bool down = (GetAsyncKeyState(g_key) & 0x8000) != 0;
    const bool pressed = down && !g_keyDown && window && GetForegroundWindow() == window;
    g_keyDown = down;
    if (pressed || (g_atPresent && g_presents == g_atPresent)) BeginCapture(device);
}

bool Capturing(void* device) { return g_capture.file && g_capture.device == device; }

void OnDraw(void* device, const char* call, DWORD type, UINT primitives, UINT vertices, UINT first, UINT upStride) {
    if (!Capturing(device)) return;
    if (++g_capture.draws > kMaxDraws) return;
    auto& c = g_capture;
    char head[160];
    std::snprintf(head, sizeof head, "#%u %s %s prims=%u verts=%u", c.draws, call, capture::PrimitiveName(type),
                  primitives, vertices);
    std::string line = head;

    DWORD vs = 0, ps = 0;
    Slot<d3d8::GetShader>(device, d3d8::kGetVertexShader)(device, &vs);
    Slot<d3d8::GetShader>(device, d3d8::kGetPixelShader)(device, &ps);
    UINT stride = upStride;
    if (!upStride) {
        void* buffer = nullptr;
        if (SUCCEEDED(Slot<d3d8::GetStreamSource>(device, d3d8::kGetStreamSource)(device, 0, &buffer, &stride)))
            Release(buffer);
    }
    char text[96];
    if (c.first || vs != c.vertexShader) {
        std::snprintf(text, sizeof text, " vs=0x%lx", vs);
        line += text;
        // Programmable shader handles are odd in D3D8; even handles are fixed-function vertex formats.
        if (!(vs & 1)) line += "(" + capture::FvfName(vs) + ")";
    }
    if (c.first || ps != c.pixelShader) {
        std::snprintf(text, sizeof text, " ps=0x%lx", ps);
        line += text;
    }
    if (c.first || stride != c.stride) line += " stride=" + std::to_string(stride);
    c.vertexShader = vs, c.pixelShader = ps, c.stride = stride;

    void* target = nullptr;
    if (SUCCEEDED(Slot<d3d8::GetRenderTarget>(device, d3d8::kGetRenderTarget)(device, &target))) {
        if (c.first || target != c.renderTarget) {
            d3d8::SurfaceDesc desc{};
            line += " rt=" + Hex(target);
            if (target && SUCCEEDED(Slot<d3d8::GetSurfaceDesc>(target, d3d8::kSurfaceGetDesc)(target, &desc)))
                line += "(" + Describe(desc) + ")";
        }
        c.renderTarget = target;
        Release(target);
    }
    d3d8::Viewport viewport{};
    if (SUCCEEDED(Slot<d3d8::GetViewport>(device, d3d8::kGetViewport)(device, &viewport)) &&
        (c.first || std::memcmp(&viewport, &c.viewport, sizeof viewport) != 0)) {
        std::snprintf(text, sizeof text, " viewport=%lu,%lu %lux%lu z=%g..%g", viewport.X, viewport.Y,
                      viewport.Width, viewport.Height, viewport.MinZ, viewport.MaxZ);
        line += text;
        c.viewport = viewport;
    }
    d3d8::Matrix matrix{};
    if (SUCCEEDED(Slot<d3d8::GetTransform>(device, d3d8::kGetTransform)(device, d3d8::kProjection, &matrix)) &&
        (c.first || std::memcmp(&matrix, &c.projection, sizeof matrix) != 0)) {
        std::snprintf(text, sizeof text, " proj(m11=%g m22=%g m33=%g m43=%g m34=%g)", matrix.m[0][0], matrix.m[1][1],
                      matrix.m[2][2], matrix.m[3][2], matrix.m[2][3]);
        line += text;
        c.projection = matrix;
    }
    // The engine folds the view into the world matrix, so its translation is the object's camera-space position.
    if (SUCCEEDED(Slot<d3d8::GetTransform>(device, d3d8::kGetTransform)(device, d3d8::kWorld, &matrix)) &&
        (c.first || std::memcmp(&matrix, &c.world, sizeof matrix) != 0)) {
        std::snprintf(text, sizeof text, " pos=(%.2f,%.2f,%.2f)", matrix.m[3][0], matrix.m[3][1], matrix.m[3][2]);
        line += text;
        c.world = matrix;
    }
    Write(line);

    uint32_t states[capture::kMaxStates]{};
    bool known[capture::kMaxStates]{};
    for (size_t i = 0; i < capture::kRenderStateCount; ++i) {
        DWORD value = 0;
        known[i] = SUCCEEDED(Slot<d3d8::GetRenderState>(device, d3d8::kGetRenderState)(
            device, capture::kRenderStates[i].id, &value));
        states[i] = value;
    }
    line = "    rs";
    capture::AppendChanges(line, capture::kRenderStates, capture::kRenderStateCount, c.renderStates, states, known,
                           c.first);
    if (line.size() > 6) Write(line);
    std::memcpy(c.renderStates, states, sizeof states);

    bool active = true;
    for (DWORD stage = 0; stage < kStages; ++stage) {
        uint32_t values[capture::kMaxStates]{};
        bool stageKnown[capture::kMaxStates]{};
        for (size_t i = 0; i < capture::kStageStateCount; ++i) {
            DWORD value = 0;
            stageKnown[i] = SUCCEEDED(Slot<d3d8::GetTextureStageState>(device, d3d8::kGetTextureStageState)(
                device, stage, capture::kStageStates[i].id, &value));
            values[i] = value;
        }
        const bool disabled = stageKnown[0] && values[0] == kTopDisable;
        if (active) {
            line = "    ts" + std::to_string(stage);
            const bool all = c.first || !c.stageShown[stage];
            if (disabled) {
                if (all || c.stageStates[stage][0] != values[0]) line += " COLOROP=DISABLE";
                if (ps) {  // a pixel shader samples textures whatever the stage's operation
                    void* texture = nullptr;
                    Slot<d3d8::GetTexture>(device, d3d8::kGetTexture)(device, stage, &texture);
                    if (texture) {
                        line += TextureLine(stage, texture);
                        DumpTexture(texture);
                    }
                    Release(texture);
                }
            } else {
                capture::AppendChanges(line, capture::kStageStates, capture::kStageStateCount, c.stageStates[stage],
                                       values, stageKnown, all);
                void* texture = nullptr;
                Slot<d3d8::GetTexture>(device, d3d8::kGetTexture)(device, stage, &texture);
                if (all || texture != c.textures[stage]) line += TextureLine(stage, texture);
                if (texture) DumpTexture(texture);
                c.textures[stage] = texture;
                Release(texture);
            }
            if (line.size() > 7) Write(line);
        }
        c.stageShown[stage] = active;
        std::memcpy(c.stageStates[stage], values, sizeof values);
        if (disabled && !ps) active = false;
    }
    if (g_logVertices) WriteVertices(device, call, vs, stride, first, vertices);
    c.first = false;
}

void OnClear(void* device, DWORD rects, DWORD flags, DWORD color, float z, DWORD stencil) {
    if (!Capturing(device)) return;
    ++g_capture.events;
    char text[128];
    std::snprintf(text, sizeof text, "Clear rects=%lu flags=0x%lx color=0x%08lx z=%g stencil=%lu", rects, flags, color,
                  z, stencil);
    Write(text);
}

void OnSetRenderTarget(void* device, void* target, void* depth, HRESULT result) {
    if (!Capturing(device)) return;
    ++g_capture.events;
    Write("SetRenderTarget target=" + Hex(target) + " depth=" + Hex(depth) +
          (SUCCEEDED(result) ? "" : " FAILED"));
}

void Finish() {
    if (!g_capture.file) return;
    std::fprintf(g_capture.file, "End of frame: %u draws (%u written), %u events, %u textures saved.\n",
                 g_capture.draws, g_capture.draws < kMaxDraws ? g_capture.draws : kMaxDraws, g_capture.events,
                 g_capture.dumped);
    fclose(g_capture.file);
    g_capture.file = nullptr;
    g_capture.device = nullptr;
    if (g_log) g_log("capture: wrote %ls (%u draws, %u textures)", g_capture.folder, g_capture.draws, g_capture.dumped);
}

}  // namespace framecap
