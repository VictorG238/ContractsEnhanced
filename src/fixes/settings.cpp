#include "settings.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cwchar>
#include <cstring>

#include <string>
#include <vector>

#include "../common/d3d8_min.h"
#include "../common/game_ini.h"
#include "fix.h"
#include "framelimit.h"
#include "aspect.h"

namespace contracts {
namespace {

enum Key : unsigned {
    Toggle = 1 << 0, Escape = 1 << 1, Up = 1 << 2, Down = 1 << 3, Left = 1 << 4,
    Right = 1 << 5, Activate = 1 << 6, MouseLeft = 1 << 7, MouseRight = 1 << 8,
};
constexpr int kKeys[] = {VK_F10, VK_ESCAPE, VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_RETURN, VK_LBUTTON, VK_RBUTTON};

enum class Capture { Closed, Open, Releasing };
std::atomic<Capture> g_capture{Capture::Closed};
std::atomic<LONG> g_mouseX{0}, g_mouseY{0}, g_wheel{0};
std::atomic<HWND> g_inputWindow{nullptr};
std::atomic<unsigned> g_messageEdges{0};
HHOOK g_messageHook = nullptr;
DWORD g_messageThread = 0;

unsigned KeyMask(WPARAM vk) {
    for (unsigned i = 0; i < ARRAYSIZE(kKeys); ++i)
        if (vk == static_cast<WPARAM>(kKeys[i])) return 1u << i;
    return 0;
}

LRESULT CALLBACK CaptureMessages(int code, WPARAM removal, LPARAM data) {
    if (code >= 0 && removal == PM_REMOVE && data) {
        auto& message = *reinterpret_cast<MSG*>(data);
        const HWND target = g_inputWindow.load();
        if (target && message.hwnd == target) {
            const bool capturing = g_capture.load(std::memory_order_relaxed) != Capture::Closed;
            const bool keyDown = message.message == WM_KEYDOWN || message.message == WM_SYSKEYDOWN;
            const bool keyUp = message.message == WM_KEYUP || message.message == WM_SYSKEYUP;
            const unsigned key = keyDown || keyUp ? KeyMask(message.wParam) : 0;
            // Bit 30 records the key's previous state. Held keys produce one row/choice step per press.
            if (keyDown && (capturing || key == Toggle) &&
                !(static_cast<ULONG_PTR>(message.lParam) & (1u << 30))) {
                g_messageEdges.fetch_or(key, std::memory_order_relaxed);
            }
            if (capturing && (message.message == WM_LBUTTONDOWN || message.message == WM_RBUTTONDOWN)) {
                g_messageEdges.fetch_or(message.message == WM_LBUTTONDOWN ? MouseLeft : MouseRight,
                                        std::memory_order_relaxed);
            }
            if (key == Toggle || (capturing && (keyDown || keyUp || message.message == WM_CHAR ||
                                               message.message == WM_SYSCHAR))) {
                message.message = WM_NULL;
            }
        }
    }
    return CallNextHookEx(nullptr, code, removal, data);
}

void UpdateMessageHook(const FixContext& context, HWND window) {
    if (window == g_inputWindow.load()) return;
    g_inputWindow.store(window);
    g_messageEdges.store(0);

    DWORD process = 0;
    const DWORD thread = window ? GetWindowThreadProcessId(window, &process) : 0;
    if (g_messageHook && thread == g_messageThread) return;
    if (g_messageHook) {
        UnhookWindowsHookEx(g_messageHook);
        g_messageHook = nullptr;
    }
    g_messageThread = thread;
    if (thread && process == GetCurrentProcessId()) {
        g_messageHook = SetWindowsHookExW(WH_GETMESSAGE, CaptureMessages, nullptr, thread);
        context.log(g_messageHook ? "settings: window key hook ready"
                                  : "settings: window key hook unavailable; using held-key input");
    }
}

using DirectInputCreate = HRESULT (WINAPI*)(HINSTANCE, DWORD, const GUID&, void**, void*);
using CreateInputDevice = HRESULT (WINAPI*)(void*, const GUID&, void**, void*);
using GetInputState = HRESULT (WINAPI*)(void*, DWORD, void*);
using GetInputData = HRESULT (WINAPI*)(void*, DWORD, void*, DWORD*, DWORD);
using GetInputCapabilities = HRESULT (WINAPI*)(void*, void*);

struct InputHook {
    void** table;
    GetInputState state;
    GetInputData data;
};

InputHook g_hooks[2]{};
std::atomic<unsigned> g_hookCount{0};
std::atomic<bool> g_inputSetup{false};
std::atomic<bool> g_inputReady{false};

const InputHook* FindHook(void* self) {
    auto** table = *static_cast<void***>(self);
    const unsigned count = g_hookCount.load(std::memory_order_acquire);
    for (unsigned i = 0; i < count; ++i)
        if (g_hooks[i].table == table) return &g_hooks[i];
    return nullptr;
}

enum class InputKind { Other, Mouse, Keyboard };

InputKind IdentifyInput(void* self) {
    // DIDEVCAPS: eleven DWORD fields, with dwDevType at index 2.
    DWORD caps[11]{sizeof caps};
    if (FAILED(d3d8::MethodAt<GetInputCapabilities>(self, 3)(self, caps))) return InputKind::Other;
    switch (caps[2] & 0xff) {
        case 0x12: return InputKind::Mouse;     // DI8DEVTYPE_MOUSE
        case 0x13: return InputKind::Keyboard;  // DI8DEVTYPE_KEYBOARD
        default: return InputKind::Other;
    }
}

HRESULT WINAPI InputState(void* self, DWORD size, void* state) {
    const auto* hook = FindHook(self);
    if (!hook) return E_FAIL;
    const HRESULT result = hook->state(self, size, state);
    const auto capture = g_capture.load(std::memory_order_relaxed);
    if (FAILED(result) || !state || capture == Capture::Closed) return result;

    const auto kind = IdentifyInput(self);
    if (capture == Capture::Open && kind == InputKind::Mouse && (size == 16 || size == 20)) {
        LONG axes[3];
        std::memcpy(axes, state, sizeof axes);
        g_mouseX.fetch_add(axes[0], std::memory_order_relaxed);
        g_mouseY.fetch_add(axes[1], std::memory_order_relaxed);
        g_wheel.fetch_add(axes[2], std::memory_order_relaxed);
    }
    if (kind != InputKind::Other) std::memset(state, 0, size);
    return result;
}

HRESULT WINAPI InputData(void* self, DWORD size, void* data, DWORD* count, DWORD flags) {
    const auto* hook = FindHook(self);
    if (!hook) return E_FAIL;
    const auto capture = g_capture.load(std::memory_order_relaxed);
    const auto kind = capture == Capture::Closed ? InputKind::Other : IdentifyInput(self);
    const HRESULT result = hook->data(self, size, data, count,
                                      kind == InputKind::Other ? flags : flags & ~1u);  // DIGDD_PEEK
    if (FAILED(result) || !count || kind == InputKind::Other) return result;

    if (capture == Capture::Open && kind == InputKind::Mouse && data && size >= 2 * sizeof(DWORD)) {
        // DIDEVICEOBJECTDATA starts with dwOfs and dwData in both the DX3 and DX8 layouts.
        const auto* entry = static_cast<const uint8_t*>(data);
        for (DWORD i = 0; i < *count; ++i, entry += size) {
            DWORD offset;
            LONG motion;
            std::memcpy(&offset, entry, sizeof offset);
            std::memcpy(&motion, entry + sizeof offset, sizeof motion);
            switch (offset) {
                case 0: g_mouseX.fetch_add(motion, std::memory_order_relaxed); break;
                case 4: g_mouseY.fetch_add(motion, std::memory_order_relaxed); break;
                case 8: g_wheel.fetch_add(motion, std::memory_order_relaxed); break;
            }
        }
    }
    *count = 0;
    return result;
}

bool HookInputDevice(void* device) {
    if (FindHook(device)) return true;
    const unsigned index = g_hookCount.load(std::memory_order_relaxed);
    if (index >= ARRAYSIZE(g_hooks)) return false;
    auto** table = *static_cast<void***>(device);
    constexpr unsigned kGetState = 9, kGetData = 10;  // IDirectInputDevice8
    DWORD oldProtection = 0;
    if (!VirtualProtect(table + kGetState, 2 * sizeof(void*), PAGE_READWRITE, &oldProtection)) return false;

    const auto state = reinterpret_cast<GetInputState>(table[kGetState]);
    const auto data = reinterpret_cast<GetInputData>(table[kGetData]);
    g_hooks[index] = {table, state, data};
    g_hookCount.store(index + 1, std::memory_order_release);
    void* const stateReplacement = reinterpret_cast<void*>(&InputState);
    void* const dataReplacement = reinterpret_cast<void*>(&InputData);
    const bool stateInstalled =
        InterlockedCompareExchangePointer(table + kGetState, stateReplacement, reinterpret_cast<void*>(state)) ==
        reinterpret_cast<void*>(state);
    const bool dataInstalled = stateInstalled &&
        InterlockedCompareExchangePointer(table + kGetData, dataReplacement, reinterpret_cast<void*>(data)) ==
        reinterpret_cast<void*>(data);
    if (stateInstalled && !dataInstalled)
        InterlockedCompareExchangePointer(table + kGetState, reinterpret_cast<void*>(state), stateReplacement);

    DWORD ignored = 0;
    const bool restored = VirtualProtect(table + kGetState, 2 * sizeof(void*), oldProtection, &ignored) != FALSE;
    return dataInstalled && restored;
}

void SetupInput(const FixContext& context, uintptr_t) {
    if (g_inputSetup.exchange(true)) return;
    const HMODULE module = GetModuleHandleW(L"dinput8.dll");
    const auto create = module ? reinterpret_cast<DirectInputCreate>(GetProcAddress(module, "DirectInput8Create"))
                               : nullptr;
    constexpr GUID iidA = {0xbf798030, 0x483a, 0x4da2, {0xaa, 0x99, 0x5d, 0x64, 0xed, 0x36, 0x97, 0x00}};
    constexpr GUID mouse = {0x6f1d2b60, 0xd5a0, 0x11cf, {0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
    constexpr GUID keyboard = {0x6f1d2b61, 0xd5a0, 0x11cf, {0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
    void* input = nullptr;
    bool ready = false;
    if (create && SUCCEEDED(create(GetModuleHandleW(nullptr), 0x0800, iidA, &input, nullptr)) && input) {
        ready = true;
        for (const GUID* kind : {&keyboard, &mouse}) {
            void* device = nullptr;
            if (SUCCEEDED(d3d8::MethodAt<CreateInputDevice>(input, 3)(input, *kind, &device, nullptr)) && device) {
                const bool installed = HookInputDevice(device);
                ready = ready && installed;
                d3d8::MethodAt<d3d8::Release>(device, d3d8::kRelease)(device);
            } else {
                ready = false;
            }
        }
        d3d8::MethodAt<d3d8::Release>(input, d3d8::kRelease)(input);
    }
    g_inputReady.store(ready);
    context.log(ready ? "settings: DirectInput keyboard and mouse captured while F10 is open"
                      : "settings: F10 unavailable because DirectInput capture could not be prepared");
}

// D3D8 interface slots and enum values for the overlay. See the reference project's d3d8_min.h.
constexpr int kCreateTexture = 20, kBeginScene = 34, kEndScene = 35, kGetViewport = 41, kSetRenderState = 50;
constexpr int kApplyStateBlock = 54, kDeleteStateBlock = 56, kCreateStateBlock = 57;
constexpr int kSetTexture = 61, kSetStageState = 63, kDrawPrimitiveUP = 72;
constexpr int kSetVertexShader = 76, kSetPixelShader = 88, kLockRect = 16, kUnlockRect = 17;
constexpr DWORD kAllState = 1, kManaged = 1, kA8R8G8B8 = 21, kTriangleList = 4, kTriangleStrip = 5;
constexpr DWORD kTransformed = 0x004, kDiffuse = 0x040, kOneUV = 0x100;

using DeviceFn = HRESULT (WINAPI*)(void*);
using DeviceWordFn = HRESULT (WINAPI*)(void*, DWORD);
using RenderStateFn = HRESULT (WINAPI*)(void*, DWORD, DWORD);
using StageStateFn = HRESULT (WINAPI*)(void*, DWORD, DWORD, DWORD);
using StateBlockFn = HRESULT (WINAPI*)(void*, DWORD, DWORD*);
using GetViewportFn = HRESULT (WINAPI*)(void*, d3d8::Viewport*);
using SetTextureFn = HRESULT (WINAPI*)(void*, DWORD, void*);
using DrawPrimitiveFn = HRESULT (WINAPI*)(void*, DWORD, UINT, const void*, UINT);
using CreateTextureFn = HRESULT (WINAPI*)(void*, UINT, UINT, UINT, DWORD, DWORD, DWORD, void**);
struct LockedRect { INT pitch; void* bits; };
using LockRectFn = HRESULT (WINAPI*)(void*, UINT, LockedRect*, const RECT*, DWORD);

// Layout in panel units. The page is painted at screen pixels (units × scale) into a power-of-two texture.
constexpr int kPanelWidth = 512, kPanelHeight = 440, kRowsTop = 70, kRowHeight = 44;
constexpr int kMaxTexture = 2048;
constexpr int kValueLeft = 280, kValueMiddle = 380;  // value column; clicks left of the middle step back
enum Row { ScreenResolution, DisplayMode, FieldOfView, FrameLimit, Defaults, ClosePanel, RowCount };
// Drawn in small capitals, like the game's own menus.
constexpr const wchar_t* kRowLabels[] = {L"Resolution", L"Display mode", L"Field of view",
                                         L"Frame rate limit", L"Restore defaults", L"Close"};
constexpr const wchar_t* kRowHelp[] = {
    L"Screen resolution written to HitmanContracts.ini. Takes effect after restarting the game.",
    L"Fullscreen or windowed, written to HitmanContracts.ini. Takes effect after restarting the game.",
    L"Gameplay camera in missions; menus keep theirs. 100% is the game's own horizontal angle, unstretched when "
    L"widescreen proportions are on; higher values show more at the sides. Applies immediately.",
    L"Caps the frame rate. Default: monitor refresh. Unlimited is not recommended: some game timing still "
    L"depends on the frame rate.",
    L"Field of view 100% and frame rate limit at monitor refresh. Resolution and display mode stay as they are.",
    L"Close this panel (F10 or Esc).",
};
constexpr bool HasValue(int row) { return row <= FrameLimit; }
constexpr int kFpsChoices[] = {0, 30, 60, 75, 90, 120, 144, 165, 240, 360, kUnlimitedFps};

struct Page {
    void* device = nullptr;
    void* texture = nullptr;
    bool dirty = true;
    bool mouseSeen = false;
    double cursorX = 0, cursorY = 0;
    unsigned previousKeys = 0;
    int selected = ScreenResolution;
    unsigned width = 0, height = 0;
    double scale = 0;                         // screen pixels per panel unit
    int pixelWidth = 0, pixelHeight = 0;      // painted size
    int textureWidth = 0, textureHeight = 0;  // power-of-two texture holding it
    const wchar_t* status = L"";
} g_page;

// HitmanContracts.ini: resolution and display mode. The original lines are kept in [original] of the mod INI on
// the first change, and pending changes are applied again at exit in case the game rewrites its file.
struct GameSettings {
    wchar_t path[MAX_PATH]{};
    std::vector<Resolution> resolutions;
    int resolution = 0;
    bool windowed = false;
    bool resolutionChanged = false, modeChanged = false;
} g_game;

bool ReadWholeFile(const wchar_t* path, std::string* out) {
    const HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                                    0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    const DWORD size = GetFileSize(file, nullptr);
    bool ok = size != INVALID_FILE_SIZE && size < (1u << 20);
    if (ok) {
        out->resize(size);
        DWORD read = 0;
        ok = size == 0 || (ReadFile(file, &(*out)[0], size, &read, nullptr) && read == size);
    }
    CloseHandle(file);
    return ok;
}

// Writes beside the target and then replaces it, so a crash cannot leave a partial game INI.
bool WriteWholeFile(const wchar_t* path, const std::string& data) {
    wchar_t temporary[MAX_PATH];
    if (swprintf_s(temporary, L"%ls.ce-tmp", path) < 0) return false;
    const HANDLE file = CreateFileW(temporary, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                                    nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = data.empty() ||
                    (WriteFile(file, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) &&
                     written == data.size());
    CloseHandle(file);
    if (ok && MoveFileExW(temporary, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    DeleteFileW(temporary);
    return false;
}

bool WriteGameIni(const FixContext& context, const char* reason) {
    if (!g_game.resolutionChanged && !g_game.modeChanged) return true;
    std::string text;
    if (!ReadWholeFile(g_game.path, &text)) {
        context.log("settings: %s: HitmanContracts.ini could not be read", reason);
        return false;
    }
    if (GetPrivateProfileIntW(L"original", L"Saved", 0, context.iniPath) != 1) {
        std::string resolution;
        wchar_t value[64]{};
        if (FindIniLine(text, "Resolution", &resolution))
            MultiByteToWideChar(CP_ACP, 0, resolution.c_str(), -1, value, ARRAYSIZE(value));
        WritePrivateProfileStringW(L"original", L"Resolution", value[0] ? value : L"(none)", context.iniPath);
        WritePrivateProfileStringW(L"original", L"Window", FindIniLine(text, "Window", nullptr) ? L"1" : L"0",
                                   context.iniPath);
        WritePrivateProfileStringW(L"original", L"Saved", L"1", context.iniPath);
    }
    std::string updated = text;
    if (g_game.resolutionChanged && g_game.resolution < static_cast<int>(g_game.resolutions.size())) {
        char value[32];
        const auto& mode = g_game.resolutions[g_game.resolution];
        sprintf_s(value, "%ux%u", mode.width, mode.height);
        updated = SetIniLine(updated, "Resolution", value);
    }
    if (g_game.modeChanged) updated = SetIniLine(updated, "Window", "", !g_game.windowed);
    if (updated == text) return true;
    const bool saved = WriteWholeFile(g_game.path, updated);
    context.log("settings: %s: HitmanContracts.ini %s", reason, saved ? "updated" : "could not be written");
    return saved;
}

void LoadGameSettings(const FixContext& context) {
    const DWORD length = GetModuleFileNameW(nullptr, g_game.path, MAX_PATH);
    wchar_t* slash = length && length < MAX_PATH ? wcsrchr(g_game.path, L'\\') : nullptr;
    if (!slash || wcscpy_s(slash + 1, MAX_PATH - (slash + 1 - g_game.path), L"HitmanContracts.ini")) {
        g_game.path[0] = 0;
        return;
    }
    Resolution current;
    std::string text, value;
    if (ReadWholeFile(g_game.path, &text)) {
        if (FindIniLine(text, "Resolution", &value)) ParseResolution(value, &current);
        g_game.windowed = FindIniLine(text, "Window", nullptr);
    }
    if (!current.width) {
        // The game uses the primary screen size when the key is missing.
        current = {static_cast<unsigned>(GetSystemMetrics(SM_CXSCREEN)),
                   static_cast<unsigned>(GetSystemMetrics(SM_CYSCREEN))};
    }
    std::vector<Resolution> modes;
    DEVMODEW mode{};
    mode.dmSize = sizeof mode;
    for (DWORD i = 0; EnumDisplaySettingsW(nullptr, i, &mode); ++i) {
        if (mode.dmBitsPerPel == 32) modes.push_back({mode.dmPelsWidth, mode.dmPelsHeight});
    }
    g_game.resolutions = ResolutionChoices(std::move(modes), current);
    for (size_t i = 0; i < g_game.resolutions.size(); ++i)
        if (g_game.resolutions[i] == current) g_game.resolution = static_cast<int>(i);
    context.log("settings: HitmanContracts.ini %ux%u %s, %u display modes, field of view %d%%", current.width,
                current.height, g_game.windowed ? "windowed" : "fullscreen",
                static_cast<unsigned>(g_game.resolutions.size()), GetFovPercent());
}

void ReleasePage(void* device) {
    if (device != g_page.device) return;
    if (g_page.texture) d3d8::MethodAt<d3d8::Release>(g_page.texture, d3d8::kRelease)(g_page.texture);
    g_page.texture = nullptr;
    g_page.device = nullptr;
    g_page.dirty = true;
}

RECT RowBounds(int row) {
    return {22, kRowsTop + kRowHeight * row, kPanelWidth - 22, kRowsTop + kRowHeight * (row + 1) - 6};
}

void Fill(HDC dc, const RECT& rect, COLORREF color) {
    SetDCBrushColor(dc, color);
    FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

void Text(HDC dc, const wchar_t* text, RECT rect, UINT alignment, COLORREF color) {
    SetTextColor(dc, color);
    DrawTextW(dc, text, -1, &rect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | alignment);
}

HFONT Font(double size, int weight, const wchar_t* face) {
    return CreateFontW(-static_cast<int>(size + 0.5), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
}

// Hitman: Contracts palette, taken from its menus: moonlit slate-blue surfaces, silver rules and white small-caps
// text. Red appears only in the CONTRACTS word, as in the game's logo.
constexpr COLORREF kSurface = RGB(12, 16, 21), kBorder = RGB(58, 70, 82), kRule = RGB(44, 54, 64);
constexpr COLORREF kSelection = RGB(28, 37, 47), kSilver = RGB(176, 192, 206), kLogoRed = RGB(176, 30, 34);
constexpr COLORREF kBright = RGB(236, 239, 242), kMuted = RGB(132, 146, 160);

// Draws `text` in small capitals like the game's menus: capitals and digits use `large`, lower-case letters are
// upper-cased in `small`, all on one baseline. Returns the width; draws nothing when `draw` is false.
int SmallCaps(HDC dc, const wchar_t* text, int x, int baseline, HFONT large, HFONT small, COLORREF color, bool draw) {
    SetTextAlign(dc, TA_LEFT | TA_BASELINE);
    SetTextColor(dc, color);
    const int start = x;
    for (const wchar_t* p = text; *p;) {
        const bool lower = IsCharLowerW(*p) != FALSE;
        const wchar_t* end = p;
        while (*end && (IsCharLowerW(*end) != FALSE) == lower) ++end;
        wchar_t run[96];
        const int length = static_cast<int>(std::min<ptrdiff_t>(end - p, ARRAYSIZE(run) - 1));
        wmemcpy(run, p, length);
        run[length] = 0;
        if (lower) CharUpperBuffW(run, length);
        SelectObject(dc, lower ? small : large);
        SIZE size{};
        GetTextExtentPoint32W(dc, run, length, &size);
        if (draw) TextOutW(dc, x, baseline, run, length);
        x += size.cx;
        p = end;
    }
    SetTextAlign(dc, TA_LEFT | TA_TOP);
    return x - start;
}

// Baseline that centres capital letters of `font` vertically in [top, bottom).
int CapBaseline(HDC dc, HFONT font, int top, int bottom) {
    SelectObject(dc, font);
    TEXTMETRICW metrics{};
    GetTextMetricsW(dc, &metrics);
    const int capHeight = metrics.tmAscent - metrics.tmInternalLeading;
    return top + (bottom - top + capHeight) / 2;
}

// A top-down 32-bit GDI bitmap to paint into.
class Canvas {
public:
    Canvas(int width, int height) : width_(width), height_(height) {
        dc_ = CreateCompatibleDC(nullptr);
        if (!dc_) return;
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = width;
        info.bmiHeader.biHeight = -height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        void* bits = nullptr;
        bitmap_ = CreateDIBSection(dc_, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (bitmap_ && bits) {
            pixels_ = static_cast<const uint32_t*>(bits);
            oldBitmap_ = SelectObject(dc_, bitmap_);
        }
    }
    ~Canvas() {
        if (oldBitmap_) SelectObject(dc_, oldBitmap_);
        if (bitmap_) DeleteObject(bitmap_);
        if (dc_) DeleteDC(dc_);
    }
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;
    bool ok() const { return pixels_ != nullptr; }
    HDC dc() const { return dc_; }

    // Copies the painting into the top-left of a managed A8R8G8B8 texture with one alpha; the rest is transparent.
    bool Upload(void* texture, int textureWidth, int textureHeight, uint32_t alpha) const {
        GdiFlush();
        LockedRect lock{};
        auto unlock = d3d8::MethodAt<DeviceWordFn>(texture, kUnlockRect);
        bool uploaded = false;
        if (SUCCEEDED(d3d8::MethodAt<LockRectFn>(texture, kLockRect)(texture, 0, &lock, nullptr, 0))) {
            if (lock.bits && lock.pitch >= textureWidth * static_cast<int>(sizeof(uint32_t))) {
                for (int y = 0; y < textureHeight; ++y) {
                    auto* target = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(lock.bits) + y * lock.pitch);
                    for (int x = 0; x < textureWidth; ++x)
                        target[x] = y < height_ && x < width_ ? alpha << 24 | (pixels_[y * width_ + x] & 0xffffffu) : 0;
                }
                uploaded = true;
            }
            uploaded = SUCCEEDED(unlock(texture, 0)) && uploaded;
        }
        return uploaded;
    }

    // For text painted in grey levels on black: the grey level becomes the alpha of `color`, over a black drop shadow
    // of the same coverage offset by `shadow` pixels at `shadowAlpha` (0..1). The rest is transparent.
    bool UploadText(void* texture, int textureWidth, int textureHeight, COLORREF color, int shadow,
                    double shadowAlpha) const {
        GdiFlush();
        const auto coverage = [this](int x, int y) {
            if (x < 0 || y < 0 || x >= width_ || y >= height_) return 0.0;
            const uint32_t p = pixels_[y * width_ + x];
            return std::max({p & 0xffu, p >> 8 & 0xffu, p >> 16 & 0xffu}) / 255.0;
        };
        LockedRect lock{};
        auto unlock = d3d8::MethodAt<DeviceWordFn>(texture, kUnlockRect);
        bool uploaded = false;
        if (SUCCEEDED(d3d8::MethodAt<LockRectFn>(texture, kLockRect)(texture, 0, &lock, nullptr, 0))) {
            if (lock.bits && lock.pitch >= textureWidth * static_cast<int>(sizeof(uint32_t))) {
                for (int y = 0; y < textureHeight; ++y) {
                    auto* target = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(lock.bits) + y * lock.pitch);
                    for (int x = 0; x < textureWidth; ++x) {
                        const double text = coverage(x, y);
                        const double dark = std::min(1.0, coverage(x - shadow, y - shadow) * 1.6) * shadowAlpha;
                        const double alpha = text + dark * (1.0 - text);
                        const double light = alpha > 0.0 ? text / alpha : 0.0;  // the shadow part is black
                        const auto channel = [light](int value) { return static_cast<uint32_t>(value * light + 0.5); };
                        target[x] = static_cast<uint32_t>(alpha * 255.0 + 0.5) << 24 | channel(GetRValue(color)) << 16 |
                                    channel(GetGValue(color)) << 8 | channel(GetBValue(color));
                    }
                }
                uploaded = true;
            }
            uploaded = SUCCEEDED(unlock(texture, 0)) && uploaded;
        }
        return uploaded;
    }

private:
    int width_, height_;
    HDC dc_ = nullptr;
    HBITMAP bitmap_ = nullptr;
    HGDIOBJ oldBitmap_ = nullptr;
    const uint32_t* pixels_ = nullptr;
};

bool PaintPage() {
    const double s = g_page.scale;
    const int width = g_page.pixelWidth, height = g_page.pixelHeight;
    const auto px = [s](RECT r) {
        return RECT{static_cast<LONG>(r.left * s + 0.5), static_cast<LONG>(r.top * s + 0.5),
                    static_cast<LONG>(r.right * s + 0.5), static_cast<LONG>(r.bottom * s + 0.5)};
    };
    Canvas canvas(width, height);
    if (!canvas.ok()) return false;
    HDC dc = canvas.dc();
    HFONT title = Font(22 * s, FW_NORMAL, L"Times New Roman");
    HFONT large = Font(17 * s, FW_NORMAL, L"Tahoma");
    HFONT small = Font(13 * s, FW_NORMAL, L"Tahoma");
    HFONT help = Font(13 * s, FW_NORMAL, L"Tahoma");
    HGDIOBJ oldFont = SelectObject(dc, title ? title : GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(dc, TRANSPARENT);
    const int border = std::max(1, static_cast<int>(s + 0.5));
    Fill(dc, {0, 0, width, height}, kBorder);
    Fill(dc, {border, border, width - border, height - border}, kSurface);
    Fill(dc, px({22, 54, kPanelWidth - 22, 55}), kSilver);
    // Serif title spaced like the logo: CONTRACTS in red, ENHANCED in silver.
    SetTextCharacterExtra(dc, static_cast<int>(4 * s));
    Text(dc, L"CONTRACTS", px({22, 12, kPanelWidth - 22, 50}), DT_LEFT, kLogoRed);
    SIZE measured{};
    GetTextExtentPoint32W(dc, L"CONTRACTS ", 10, &measured);
    RECT enhanced = px({22, 12, kPanelWidth - 22, 50});
    enhanced.left += measured.cx;
    Text(dc, L"ENHANCED", enhanced, DT_LEFT, kSilver);
    SetTextCharacterExtra(dc, static_cast<int>(0.5 * s));
    for (int row = 0; row < RowCount; ++row) {
        const bool selected = row == g_page.selected;
        const RECT rect = px(RowBounds(row));
        if (selected) {
            Fill(dc, rect, kSelection);
            Fill(dc, {rect.left, rect.top, rect.left + std::max(2, static_cast<int>(2 * s)), rect.bottom}, kSilver);
        }
        const int baseline = CapBaseline(dc, large, rect.top, rect.bottom);
        SmallCaps(dc, kRowLabels[row], rect.left + static_cast<int>(14 * s), baseline, large, small,
                  selected ? kBright : kMuted, true);
    }

    for (int row = 0; row < RowCount; ++row) {
        if (!HasValue(row)) continue;
        wchar_t value[64]{};
        switch (row) {
            case ScreenResolution:
                if (g_game.resolutions.empty()) {
                    wcscpy_s(value, L"Unknown");
                } else {
                    const auto& mode = g_game.resolutions[g_game.resolution];
                    swprintf_s(value, L"%u x %u%ls", mode.width, mode.height, g_game.resolutionChanged ? L" *" : L"");
                }
                break;
            case DisplayMode:
                swprintf_s(value, L"%ls%ls", g_game.windowed ? L"Windowed" : L"Fullscreen",
                           g_game.modeChanged ? L" *" : L"");
                break;
            case FieldOfView:
                if (CameraFovAvailable()) {
                    swprintf_s(value, L"%d%%  (%.0f°)", GetFovPercent(), FovDegrees(GetFovPercent()));
                } else {
                    wcscpy_s(value, L"Unavailable");
                }
                break;
            case FrameLimit: {
                const int limit = GetFrameLimit();
                if (limit == 0) wcscpy_s(value, L"Monitor refresh");
                else if (limit == kUnlimitedFps) wcscpy_s(value, L"Unlimited");
                else swprintf_s(value, L"%d FPS", limit);
                break;
            }
        }
        wchar_t choice[80];
        swprintf_s(choice, L"<   %ls   >", value);
        const RECT rect = px(RowBounds(row));
        const int baseline = CapBaseline(dc, large, rect.top, rect.bottom);
        const int right = rect.right - static_cast<int>(12 * s);
        const int textWidth = SmallCaps(dc, choice, 0, baseline, large, small, 0, false);
        SmallCaps(dc, choice, right - textWidth, baseline, large, small,
                  row == g_page.selected ? kBright : kMuted, true);
    }
    SetTextCharacterExtra(dc, 0);

    if (help) SelectObject(dc, help);
    const int helpTop = kRowsTop + kRowHeight * RowCount + 6;
    RECT helpBounds = px({22, helpTop, kPanelWidth - 22, helpTop + 52});
    SetTextColor(dc, kMuted);
    DrawTextW(dc, kRowHelp[g_page.selected], -1, &helpBounds, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
    Text(dc, g_page.status, px({22, helpTop + 52, kPanelWidth - 22, helpTop + 74}), DT_LEFT, kSilver);
    Fill(dc, px({22, kPanelHeight - 32, kPanelWidth - 22, kPanelHeight - 31}), kRule);
    Text(dc, L"Arrows to adjust   Enter to select   F10 or Esc to close",
         px({22, kPanelHeight - 30, kPanelWidth - 22, kPanelHeight - 6}), DT_LEFT, kMuted);
    SelectObject(dc, oldFont);
    for (HFONT font : {title, large, small, help})
        if (font) DeleteObject(font);
    return canvas.Upload(g_page.texture, g_page.textureWidth, g_page.textureHeight, 0xf4);
}

struct PanelBounds {
    double left, top, scale;
};

int PowerOfTwo(int value) {
    int result = 1;
    while (result < value) result <<= 1;
    return result;
}

// Draws over the finished frame: saves every device state, sets a plain alpha-blended 2D pipeline on the full back
// buffer, runs `draw` inside an own scene, then restores the state and the proxy's tracked viewport.
template <typename Draw>
bool DrawOverlay(void* device, unsigned width, unsigned height, Draw draw) {
    d3d8::Viewport previousViewport{};
    if (FAILED(d3d8::MethodAt<GetViewportFn>(device, kGetViewport)(device, &previousViewport))) return false;
    DWORD block;
    if (FAILED(d3d8::MethodAt<StateBlockFn>(device, kCreateStateBlock)(device, kAllState, &block))) return false;
    bool drawn = false;
    if (SUCCEEDED(d3d8::MethodAt<DeviceFn>(device, kBeginScene)(device))) {
        const d3d8::Viewport viewport{0, 0, width, height, 0.0f, 1.0f};
        const auto setRender = d3d8::MethodAt<RenderStateFn>(device, kSetRenderState);
        const auto setStage = d3d8::MethodAt<StageStateFn>(device, kSetStageState);
        d3d8::MethodAt<d3d8::SetViewport>(device, d3d8::kSetViewport)(device, &viewport);
        d3d8::MethodAt<DeviceWordFn>(device, kSetPixelShader)(device, 0);

        constexpr DWORD render[][2] = {
            {7, 0}, {8, 3}, {14, 0}, {15, 0}, {19, 5}, {20, 6}, {22, 1},
            {27, 1}, {28, 0}, {52, 0}, {137, 0}, {168, 15}, {171, 1},
        };
        constexpr DWORD stages[][2] = {
            {1, 2}, {2, 2}, {4, 2}, {5, 2}, {11, 0}, {13, 3},
            {14, 3}, {16, 2}, {17, 2}, {18, 0}, {24, 0},
        };
        for (const auto& setting : render) setRender(device, setting[0], setting[1]);
        for (const auto& setting : stages) setStage(device, 0, setting[0], setting[1]);
        setStage(device, 1, 1, 1);  // Disable color and alpha in the second texture stage.
        setStage(device, 1, 4, 1);
        drawn = draw();
        d3d8::MethodAt<DeviceFn>(device, kEndScene)(device);
    }
    const HRESULT restored = d3d8::MethodAt<DeviceWordFn>(device, kApplyStateBlock)(device, block);
    // Restore the proxy's tracked viewport as well as the device's state-block values.
    const HRESULT viewportRestored = d3d8::MethodAt<d3d8::SetViewport>(device, d3d8::kSetViewport)(device,
                                                                                                &previousViewport);
    d3d8::MethodAt<DeviceWordFn>(device, kDeleteStateBlock)(device, block);
    return drawn && SUCCEEDED(restored) && SUCCEEDED(viewportRestored);
}

// Texel-aligned 1:1 quad of the top-left `width` x `height` of `texture`, its top-left corner at screen pixel
// (left, top). Inside DrawOverlay.
bool DrawTexturedQuad(void* device, void* texture, float left, float top, int width, int height, int textureWidth,
                      int textureHeight) {
    struct TextureVertex { float x, y, z, rhw, u, v; };
    const float x0 = left - 0.5f, y0 = top - 0.5f, x1 = x0 + width, y1 = y0 + height;
    const float u = static_cast<float>(width) / textureWidth, v = static_cast<float>(height) / textureHeight;
    const TextureVertex vertices[] = {{x0, y0, 0, 1, 0, 0}, {x1, y0, 0, 1, u, 0}, {x0, y1, 0, 1, 0, v},
                                      {x1, y1, 0, 1, u, v}};
    d3d8::MethodAt<SetTextureFn>(device, kSetTexture)(device, 0, texture);
    d3d8::MethodAt<DeviceWordFn>(device, kSetVertexShader)(device, kTransformed | kOneUV);
    return SUCCEEDED(d3d8::MethodAt<DrawPrimitiveFn>(device, kDrawPrimitiveUP)(device, kTriangleStrip, 2, vertices,
                                                                                sizeof(TextureVertex)));
}

bool DrawPage(void* device, unsigned width, unsigned height, const PanelBounds& panel) {
    if (g_page.device != device) ReleasePage(g_page.device);
    // Paint at screen pixels so text stays sharp at any resolution.
    const double scale = std::min(panel.scale, static_cast<double>(kMaxTexture) / kPanelWidth);
    if (scale != g_page.scale) {
        ReleasePage(g_page.device);
        g_page.scale = scale;
        g_page.pixelWidth = static_cast<int>(kPanelWidth * scale + 0.5);
        g_page.pixelHeight = static_cast<int>(kPanelHeight * scale + 0.5);
        g_page.textureWidth = PowerOfTwo(g_page.pixelWidth);
        g_page.textureHeight = PowerOfTwo(g_page.pixelHeight);
    }
    if (!g_page.texture) {
        auto create = d3d8::MethodAt<CreateTextureFn>(device, kCreateTexture);
        if (FAILED(create(device, g_page.textureWidth, g_page.textureHeight, 1, 0, kA8R8G8B8, kManaged,
                          &g_page.texture)) || !g_page.texture)
            return false;
        g_page.device = device;
        g_page.dirty = true;
    }
    if (g_page.dirty) {
        if (!PaintPage()) return false;
        g_page.dirty = false;
    }

    // Texel-aligned 1:1 quad, centred on the panel bounds.
    const double centreX = panel.left + kPanelWidth * panel.scale / 2.0;
    const double centreY = panel.top + kPanelHeight * panel.scale / 2.0;
    const float left = std::floor(static_cast<float>(centreX - g_page.pixelWidth / 2.0));
    const float top = std::floor(static_cast<float>(centreY - g_page.pixelHeight / 2.0));
    return DrawOverlay(device, width, height, [&] {
        const bool drawn = DrawTexturedQuad(device, g_page.texture, left, top, g_page.pixelWidth, g_page.pixelHeight,
                                            g_page.textureWidth, g_page.textureHeight);
        if (g_page.mouseSeen) {
            struct ColorVertex { float x, y, z, rhw; DWORD color; };
            const float x = static_cast<float>(g_page.cursorX);
            const float y = static_cast<float>(g_page.cursorY);
            const float size = static_cast<float>(16 * panel.scale);
            constexpr DWORD white = 0xffececee;
            const ColorVertex marker[] = {{x, y, 0, 1, white}, {x + size * 0.7f, y + size * 0.7f, 0, 1, white},
                                          {x, y + size, 0, 1, white}};
            const auto setStage = d3d8::MethodAt<StageStateFn>(device, kSetStageState);
            d3d8::MethodAt<SetTextureFn>(device, kSetTexture)(device, 0, nullptr);
            d3d8::MethodAt<DeviceWordFn>(device, kSetVertexShader)(device, kTransformed | kDiffuse);
            setStage(device, 0, 2, 0);  // Color and alpha from vertex diffuse.
            setStage(device, 0, 5, 0);
            d3d8::MethodAt<DrawPrimitiveFn>(device, kDrawPrimitiveUP)(device, kTriangleList, 1, marker,
                                                                      sizeof(ColorVertex));
        }
        return drawn;
    });
}

// "F10" hint drawn in the bottom-right corner of the main menu while the panel is closed, as in the reference
// (Hitman 2 Enhanced shows "F10: Hitman 2 Enhanced settings" on its menu screens). It is lettered like the menu
// itself, without a box: small capitals, the key bright and the label in the dimmer grey of unselected items, with a
// soft shadow. Units: pixels at 1080 lines. The right margin mirrors the logo's left margin (x ~45 at 1920x1080) and
// the baseline sits on the CONTRACTS lettering's (y ~985), 86 px above the bottom edge.
constexpr int kHintWidth = 400, kHintHeight = 30, kHintMargin = 45, kHintBottom = 86;
constexpr const wchar_t* kHintKey = L"F10";
constexpr const wchar_t* kHintLabel = L"Contracts Enhanced settings";
constexpr COLORREF kHintText = RGB(226, 230, 234);

// The menus use Bank Gothic Light (BNKGOTHL.TTF glyph pages in MainMenu.TEX), which Windows does not include and the
// game does not ship as a font file. The hint uses it when installed, else Century Gothic (similarly wide and
// geometric), else Tahoma.
const wchar_t* MenuFace() {
    static const wchar_t* const face = [] {
        HDC dc = CreateCompatibleDC(nullptr);
        const wchar_t* found = L"Tahoma";
        for (const wchar_t* candidate : {L"BankGothic Lt BT", L"Bank Gothic", L"Century Gothic"}) {
            HFONT font = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS,
                                     CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, candidate);
            wchar_t name[LF_FACESIZE]{};
            if (font && dc) {
                HGDIOBJ old = SelectObject(dc, font);
                GetTextFaceW(dc, LF_FACESIZE, name);
                SelectObject(dc, old);
            }
            if (font) DeleteObject(font);
            if (_wcsicmp(name, candidate) == 0) {
                found = candidate;
                break;
            }
        }
        if (dc) DeleteDC(dc);
        return found;
    }();
    return face;
}

// Grey-level (antialiased, not ClearType) font: the hint turns grey levels into alpha.
HFONT HintFont(double size) {
    return CreateFontW(-static_cast<int>(size + 0.5), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, MenuFace());
}

struct Hint {
    void* device = nullptr;
    void* texture = nullptr;
    double scale = 0;
    int pixelWidth = 0, pixelHeight = 0, textureWidth = 0, textureHeight = 0;
} g_hint;
bool g_hintFailed = false, g_hintLogged = false;

void ReleaseHint(void* device) {
    if (device != g_hint.device) return;
    if (g_hint.texture) d3d8::MethodAt<d3d8::Release>(g_hint.texture, d3d8::kRelease)(g_hint.texture);
    g_hint = Hint{};
}

// Hint size and place for a back buffer: scaled with its height, inside the bottom-right corner.
struct HintBounds {
    double scale;
    int left, top, width, height;
};
HintBounds HintPlacement(unsigned width, unsigned height) {
    const double scale = std::clamp(height / 1080.0, 0.5, static_cast<double>(kMaxTexture) / kHintWidth);
    const int w = static_cast<int>(kHintWidth * scale + 0.5), h = static_cast<int>(kHintHeight * scale + 0.5);
    const int margin = static_cast<int>(kHintMargin * scale + 0.5), bottom = static_cast<int>(kHintBottom * scale + 0.5);
    return {scale, static_cast<int>(width) - w - margin, static_cast<int>(height) - h - bottom, w, h};
}

bool PaintHint() {
    const double s = g_hint.scale;
    Canvas canvas(g_hint.pixelWidth, g_hint.pixelHeight);
    if (!canvas.ok()) return false;
    HDC dc = canvas.dc();
    HFONT large = HintFont(16 * s);
    HFONT small = HintFont(12 * s);
    HGDIOBJ oldFont = SelectObject(dc, large ? large : GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(dc, TRANSPARENT);
    Fill(dc, {0, 0, g_hint.pixelWidth, g_hint.pixelHeight}, RGB(0, 0, 0));
    // Grey levels: 255 = full kHintText, 150 = the dimmer label. Right-aligned, room left for the shadow.
    SetTextCharacterExtra(dc, std::max(1, static_cast<int>(1.2 * s + 0.5)));
    const int shadow = std::max(1, static_cast<int>(1.5 * s + 0.5));
    const int baseline = CapBaseline(dc, large, 0, g_hint.pixelHeight);
    const int gap = static_cast<int>(12 * s + 0.5);
    const int keyWidth = SmallCaps(dc, kHintKey, 0, baseline, large, small, 0, false);
    const int labelWidth = SmallCaps(dc, kHintLabel, 0, baseline, large, small, 0, false);
    const int left = std::max(0, g_hint.pixelWidth - shadow - 1 - labelWidth - gap - keyWidth);
    SmallCaps(dc, kHintKey, left, baseline, large, small, RGB(255, 255, 255), true);
    SmallCaps(dc, kHintLabel, left + keyWidth + gap, baseline, large, small, RGB(150, 150, 150), true);
    SetTextCharacterExtra(dc, 0);
    SelectObject(dc, oldFont);
    for (HFONT font : {large, small})
        if (font) DeleteObject(font);
    return canvas.UploadText(g_hint.texture, g_hint.textureWidth, g_hint.textureHeight, kHintText, shadow, 0.7);
}

bool DrawHint(void* device, unsigned width, unsigned height) {
    const HintBounds bounds = HintPlacement(width, height);
    if (g_hint.device != device || g_hint.scale != bounds.scale) ReleaseHint(g_hint.device);
    if (!g_hint.texture) {
        Hint hint;
        hint.scale = bounds.scale;
        hint.pixelWidth = bounds.width;
        hint.pixelHeight = bounds.height;
        hint.textureWidth = PowerOfTwo(bounds.width);
        hint.textureHeight = PowerOfTwo(bounds.height);
        auto create = d3d8::MethodAt<CreateTextureFn>(device, kCreateTexture);
        if (FAILED(create(device, hint.textureWidth, hint.textureHeight, 1, 0, kA8R8G8B8, kManaged, &hint.texture)) ||
            !hint.texture)
            return false;
        hint.device = device;
        g_hint = hint;
        if (!PaintHint()) {
            ReleaseHint(device);
            return false;
        }
    }
    return DrawOverlay(device, width, height, [&] {
        return DrawTexturedQuad(device, g_hint.texture, static_cast<float>(bounds.left),
                                static_cast<float>(bounds.top), g_hint.pixelWidth, g_hint.pixelHeight,
                                g_hint.textureWidth, g_hint.textureHeight);
    });
}

// Main menu detection for the hint: the main menu submits the 45-degree lens m11=2.414214, m33=1, m43=-5 (EXP-002).
// m22 depends on the display mode and viewport, so it is not compared: 3.007335 in a 1280x720 window, 3.218951 in
// 1920x1080 fullscreen (samples/local/run-030-fs-*.log), 5.505291 in the 550x169 load-list viewport. The logos
// submit 70 degrees (m11=1.428148), missions the gameplay camera's lens, and startup m11=m22=1.
bool IsMainMenuProjection(const d3d8::Matrix& m) {
    const auto close = [](float value, double expected) { return std::fabs(value - expected) < 1e-4; };
    return close(m.m[0][0], 2.414214) && close(m.m[2][2], 1.0) && close(m.m[3][2], -5.0);
}

// The 90-degree near 0.5 / far 10 lens (m11=m22=1, m33=1.052632, m43=-0.526316) submitted first in every logged
// scene start, before the main menu's lens or the gameplay lens (EXP-002 and the run-030 mission logs).
bool IsSceneLoadProjection(const d3d8::Matrix& m) {
    const auto close = [](float value, double expected) { return std::fabs(value - expected) < 1e-4; };
    return close(m.m[0][0], 1.0) && close(m.m[1][1], 1.0) && close(m.m[2][2], 1.052632) && close(m.m[3][2], -0.526316);
}

// Per-frame classification. The 45-degree lens is also the in-mission interface's (pause, map, inventory, run-030
// logs), so the hint is also suppressed from the first gameplay camera packet of a mission until the next scene load.
// The engine's projection setter (0x5e6780) skips SetTransform when its cached matrix is unchanged, so a frame
// without any perspective projection keeps the last one's verdict.
struct MenuFrames {
    bool sawPerspective = false, sawMenu = false, lastWasMenu = false, sawLoad = false, inMission = false;
    uint32_t packets = 0;

    void Projection(const d3d8::Matrix& m) {
        if (m.m[2][3] == 0.0f || m.m[3][3] != 0.0f) return;  // not a perspective camera
        const bool menu = IsMainMenuProjection(m);
        sawLoad |= IsSceneLoadProjection(m);
        sawPerspective = true;
        sawMenu |= menu;
        lastWasMenu = menu;
    }
    // Called once per frame before Present with GameplayCameraPackets(): true if the main menu's lens drew this frame
    // outside a mission.
    bool EndFrame(uint32_t gameplayPackets) {
        if (sawLoad) inMission = false;  // a new scene; packets from the frame that unloaded the old one are ignored
        else if (gameplayPackets != packets) inMission = true;
        packets = gameplayPackets;
        const bool menu = (sawMenu || (!sawPerspective && lastWasMenu)) && !inMission;
        sawPerspective = sawMenu = sawLoad = false;
        return menu;
    }
} g_menuFrames;

// The proxy calls this on the render thread, the same one that presents.
bool TrackProjection(d3d8::Matrix& m, const d3d8::Viewport&, unsigned, unsigned) {
    g_menuFrames.Projection(m);
    return false;
}

void ReleaseTextures(void* device) {
    ReleasePage(device);
    ReleaseHint(device);
}

unsigned Keys() {
    unsigned result = 0;
    for (unsigned i = 0; i < ARRAYSIZE(kKeys); ++i)
        if (GetAsyncKeyState(kKeys[i]) & 0x8000) result |= 1u << i;
    return result;
}

bool AnyHeldKey() {
    for (int vk = VK_LBUTTON; vk <= VK_OEM_CLEAR; ++vk)
        if (GetAsyncKeyState(vk) & 0x8000) return true;
    return false;
}

int StepFps(int current, int direction) {
    constexpr int count = ARRAYSIZE(kFpsChoices);
    for (int i = 0; i < count; ++i) {
        if (kFpsChoices[i] == current) return kFpsChoices[(i + count + direction) % count];
    }
    for (int i = 1; i < count - 1; ++i) {
        if (current < kFpsChoices[i]) return kFpsChoices[i + (direction > 0 ? 0 : -1)];
    }
    return direction > 0 ? kUnlimitedFps : kFpsChoices[count - 2];
}

void ApplyFps(const FixContext& context, int limit) {
    if (!SetFrameLimit(limit)) {
        g_page.status = L"The frame limiter is unavailable.";
    } else {
        wchar_t value[16];
        swprintf_s(value, L"%d", limit);
        const bool saved = WritePrivateProfileStringW(L"framelimit", L"MaxFps", value, context.iniPath) &&
                           WritePrivateProfileStringW(L"framelimit", L"Enabled", L"1", context.iniPath);
        g_page.status = saved ? L"" : L"Applied for this session. The settings file could not be saved.";
        context.log("settings: frame limit %d (%s)", limit, saved ? "saved" : "session only");
    }
    g_page.dirty = true;
}

void Close(const FixContext& context) {
    g_capture.store(Capture::Releasing, std::memory_order_relaxed);
    ReleasePage(g_page.device);
    context.log("settings: page closed");
}

void ApplyFov(const FixContext& context, int percent) {
    SetFovPercent(percent);
    wchar_t value[16];
    swprintf_s(value, L"%d", GetFovPercent());
    const bool saved = WritePrivateProfileStringW(L"settings", L"FovPercent", value, context.iniPath) != FALSE;
    if (!saved) g_page.status = L"Applied for this session. The settings file could not be saved.";
    context.log("settings: field of view %d%% (%s)", GetFovPercent(), saved ? "saved" : "session only");
    g_page.dirty = true;
}

void ApplyGameIni(const FixContext& context, const char* reason) {
    g_page.status = WriteGameIni(context, reason) ? L"Saved. Restart the game to apply."
                                                   : L"HitmanContracts.ini could not be updated.";
    g_page.dirty = true;
}

void Change(const FixContext& context, int row, int direction) {
    switch (row) {
        case ScreenResolution: {
            const int count = static_cast<int>(g_game.resolutions.size());
            if (!count) return;
            g_game.resolution = (g_game.resolution + direction + count) % count;
            g_game.resolutionChanged = true;
            ApplyGameIni(context, "resolution changed");
            break;
        }
        case DisplayMode:
            g_game.windowed = !g_game.windowed;
            g_game.modeChanged = true;
            ApplyGameIni(context, "display mode changed");
            break;
        case FieldOfView:
            if (CameraFovAvailable()) ApplyFov(context, GetFovPercent() + direction * kFovStep);
            break;
        case FrameLimit: ApplyFps(context, StepFps(GetFrameLimit(), direction)); break;
        case Defaults:
            ApplyFov(context, kFovDefault);
            ApplyFps(context, 0);
            break;
        case ClosePanel: Close(context); break;
    }
}

void BeforePresent(const FixContext& context, void* device, HWND window, unsigned width, unsigned height) {
    const bool mainMenu = g_menuFrames.EndFrame(GameplayCameraPackets());
    if (!g_inputReady.load() || !width || !height) return;
    UpdateMessageHook(context, window);
    const HWND foreground = GetForegroundWindow();
    const bool focused = window && (foreground == window || foreground == GetAncestor(window, GA_ROOT));
    auto capture = g_capture.load(std::memory_order_relaxed);
    const unsigned messages = g_messageEdges.exchange(0, std::memory_order_relaxed);
    if (capture == Capture::Closed && mainMenu && !g_hintFailed) {
        if (!DrawHint(device, width, height)) {
            g_hintFailed = true;  // logged once; the panel still opens with F10
            context.log("settings: could not draw the F10 hint on the current Direct3D 8 device");
        } else if (!g_hintLogged) {
            g_hintLogged = true;
            const HintBounds bounds = HintPlacement(width, height);
            context.log("settings: F10 hint shown on the main menu at %d,%d (%dx%d)", bounds.left, bounds.top,
                        bounds.width, bounds.height);
        }
    }
    if (capture == Capture::Closed && !(g_page.previousKeys & Toggle) &&
        (!focused || (!(messages & Toggle) && !(GetAsyncKeyState(VK_F10) & 0x8000)))) return;

    const unsigned keys = focused ? Keys() : 0;
    const unsigned pressed = (keys | (focused ? messages : 0)) & ~g_page.previousKeys;
    g_page.previousKeys = keys;
    if (capture == Capture::Releasing && (!focused || (!keys && !AnyHeldKey()))) {
        capture = Capture::Closed;
        g_capture.store(capture, std::memory_order_relaxed);
    }
    if (capture == Capture::Open && (!focused || (pressed & (Toggle | Escape)))) {
        Close(context);
        return;
    }

    const double scale = std::min(width / 620.0, height / 540.0);
    const PanelBounds panel{(width - kPanelWidth * scale) / 2.0, (height - kPanelHeight * scale) / 2.0, scale};
    if (capture == Capture::Closed && (pressed & Toggle)) {
        g_mouseX.exchange(0);
        g_mouseY.exchange(0);
        g_wheel.exchange(0);
        g_page.cursorX = panel.left + 32 * scale;
        g_page.cursorY = panel.top + (kRowsTop + kRowHeight / 2) * scale;
        g_page.mouseSeen = false;
        g_page.selected = ScreenResolution;
        g_page.status = L"";
        g_capture.store(Capture::Open, std::memory_order_relaxed);
        context.log("settings: page opened");
    }
    if (g_capture.load(std::memory_order_relaxed) != Capture::Open) return;

    if (g_page.width != width || g_page.height != height) {
        g_page.width = width;
        g_page.height = height;
        g_page.dirty = true;
    }
    const int selected = g_page.selected;
    if (pressed & Up) g_page.selected = (g_page.selected + RowCount - 1) % RowCount;
    if (pressed & Down) g_page.selected = (g_page.selected + 1) % RowCount;
    if (HasValue(g_page.selected)) {
        if (pressed & Left) Change(context, g_page.selected, -1);
        if (pressed & Right) Change(context, g_page.selected, 1);
    }
    if (pressed & Activate) Change(context, g_page.selected, 1);
    if (g_capture.load(std::memory_order_relaxed) != Capture::Open) return;

    const LONG dx = g_mouseX.exchange(0), dy = g_mouseY.exchange(0), wheel = g_wheel.exchange(0);
    g_page.cursorX = std::clamp(g_page.cursorX + dx, 0.0, width - 1.0);
    g_page.cursorY = std::clamp(g_page.cursorY + dy, 0.0, height - 1.0);
    if (dx || dy) g_page.mouseSeen = true;
    const double x = (g_page.cursorX - panel.left) / scale;
    const double y = (g_page.cursorY - panel.top) / scale;
    for (int row = 0; row < RowCount; ++row) {
        const RECT rect = RowBounds(row);
        if (!g_page.mouseSeen || x < rect.left || x >= rect.right || y < rect.top || y >= rect.bottom) continue;
        if (dx || dy) g_page.selected = row;
        const bool back = (pressed & MouseRight) || (HasValue(row) && x >= kValueLeft && x < kValueMiddle);
        if (pressed & (MouseLeft | MouseRight)) Change(context, row, back ? -1 : 1);
        if (HasValue(row) && wheel) Change(context, row, wheel > 0 ? 1 : -1);
        break;
    }
    if (g_page.selected != selected) g_page.dirty = true;
    if (g_capture.load(std::memory_order_relaxed) == Capture::Open && !DrawPage(device, width, height, panel)) {
        context.log("settings: could not draw the page on the current Direct3D 8 device");
        Close(context);
    }
}

bool Initialize(const FixContext& context) {
    LoadGameSettings(context);
    return true;
}

void Detach(const FixContext& context) { WriteGameIni(context, "exit"); }

}  // namespace

const Fix kSettingsFix = {L"settings",    Initialize,      nullptr,         SetupInput,
                          BeforePresent, ReleaseTextures, TrackProjection, Detach};

}  // namespace contracts
