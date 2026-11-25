#include "settings.h"

#include <algorithm>
#include <atomic>
#include <cwchar>
#include <cstring>

#include "../common/d3d8_min.h"
#include "fix.h"
#include "framelimit.h"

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

constexpr int kPanelWidth = 512, kPanelHeight = 256, kRowsTop = 64, kRowHeight = 38;
enum Row { FrameLimit, Defaults, ClosePanel, RowCount };
constexpr const wchar_t* kRowLabels[] = {L"Frame rate limit", L"Restore defaults", L"Close"};
constexpr int kFpsChoices[] = {0, 30, 60, 75, 90, 120, 144, 165, 240, 360, kUnlimitedFps};

struct Page {
    void* device = nullptr;
    void* texture = nullptr;
    bool dirty = true;
    bool mouseSeen = false;
    double cursorX = 0, cursorY = 0;
    unsigned previousKeys = 0;
    int selected = FrameLimit;
    const wchar_t* status = L"";
} g_page;

void ReleasePage(void* device) {
    if (device != g_page.device) return;
    if (g_page.texture) d3d8::MethodAt<d3d8::Release>(g_page.texture, d3d8::kRelease)(g_page.texture);
    g_page.texture = nullptr;
    g_page.device = nullptr;
    g_page.dirty = true;
}

RECT RowBounds(int row) {
    return {22, kRowsTop + kRowHeight * row, kPanelWidth - 22, kRowsTop + kRowHeight * (row + 1) - 4};
}

void Fill(HDC dc, const RECT& rect, COLORREF color) {
    SetDCBrushColor(dc, color);
    FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

void Text(HDC dc, const wchar_t* text, RECT rect, UINT alignment, COLORREF color) {
    SetTextColor(dc, color);
    DrawTextW(dc, text, -1, &rect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | alignment);
}

HFONT Font(int size, int weight) {
    return CreateFontW(-size, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

bool PaintPage() {
    void* pixels = nullptr;
    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc) return false;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = kPanelWidth;
    info.bmiHeader.biHeight = -kPanelHeight;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (!bitmap || !pixels) {
        if (bitmap) DeleteObject(bitmap);
        DeleteDC(dc);
        return false;
    }

    HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
    HFONT title = Font(25, FW_SEMIBOLD);
    HFONT body = Font(17, FW_NORMAL);
    HFONT help = Font(14, FW_NORMAL);
    HGDIOBJ oldFont = SelectObject(dc, title ? title : GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(dc, TRANSPARENT);
    constexpr COLORREF panel = RGB(12, 18, 27), edge = RGB(46, 61, 77), selection = RGB(29, 44, 61);
    constexpr COLORREF steel = RGB(111, 143, 169), bright = RGB(235, 243, 250), muted = RGB(166, 184, 199);
    Fill(dc, {0, 0, kPanelWidth, kPanelHeight}, edge);
    Fill(dc, {1, 1, kPanelWidth - 1, kPanelHeight - 1}, panel);
    Fill(dc, {22, 53, kPanelWidth - 22, 54}, edge);
    Text(dc, L"Contracts Enhanced", {22, 10, kPanelWidth - 22, 49}, DT_LEFT, bright);
    if (body) SelectObject(dc, body);
    for (int row = 0; row < RowCount; ++row) {
        const bool selected = row == g_page.selected;
        RECT rect = RowBounds(row);
        if (selected) {
            Fill(dc, rect, selection);
            Fill(dc, {rect.left, rect.top, rect.left + 2, rect.bottom}, steel);
        }
        rect.left += 12;
        Text(dc, kRowLabels[row], rect, DT_LEFT, selected ? bright : muted);
    }

    wchar_t fps[64];
    const int limit = GetFrameLimit();
    if (limit == 0) wcscpy_s(fps, L"<   Monitor refresh   >");
    else if (limit == kUnlimitedFps) wcscpy_s(fps, L"<   Unlimited   >");
    else swprintf_s(fps, L"<   %d FPS   >", limit);
    RECT choice = RowBounds(FrameLimit);
    choice.right -= 12;
    Text(dc, fps, choice, DT_RIGHT, bright);

    if (help) SelectObject(dc, help);
    Text(dc, g_page.status, {22, 178, kPanelWidth - 22, 205}, DT_LEFT, bright);
    Text(dc, L"Arrows to adjust   Enter to select   F10 or Esc to close",
         {22, 209, kPanelWidth - 22, kPanelHeight - 10}, DT_LEFT, muted);
    SelectObject(dc, oldFont);
    if (title) DeleteObject(title);
    if (body) DeleteObject(body);
    if (help) DeleteObject(help);
    GdiFlush();

    LockedRect lock{};
    auto* texture = g_page.texture;
    auto unlock = d3d8::MethodAt<DeviceWordFn>(texture, kUnlockRect);
    bool uploaded = false;
    if (SUCCEEDED(d3d8::MethodAt<LockRectFn>(texture, kLockRect)(texture, 0, &lock, nullptr, 0))) {
        if (lock.bits && lock.pitch >= kPanelWidth * static_cast<int>(sizeof(uint32_t))) {
            const auto* source = static_cast<const uint32_t*>(pixels);
            for (int y = 0; y < kPanelHeight; ++y) {
                auto* target = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(lock.bits) + y * lock.pitch);
                for (int x = 0; x < kPanelWidth; ++x)
                    target[x] = 0xf0000000u | (source[y * kPanelWidth + x] & 0xffffffu);
            }
            uploaded = true;
        }
        uploaded = SUCCEEDED(unlock(texture, 0)) && uploaded;
    }
    SelectObject(dc, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(dc);
    return uploaded;
}

struct PanelBounds {
    double left, top, scale;
};

bool DrawPage(void* device, unsigned width, unsigned height, const PanelBounds& panel) {
    if (g_page.device != device) ReleasePage(g_page.device);
    if (!g_page.texture) {
        auto create = d3d8::MethodAt<CreateTextureFn>(device, kCreateTexture);
        if (FAILED(create(device, kPanelWidth, kPanelHeight, 1, 0, kA8R8G8B8, kManaged, &g_page.texture)) ||
            !g_page.texture)
            return false;
        g_page.device = device;
    }
    if (g_page.dirty) {
        if (!PaintPage()) return false;
        g_page.dirty = false;
    }

    d3d8::Viewport previousViewport{};
    if (FAILED(d3d8::MethodAt<GetViewportFn>(device, kGetViewport)(device, &previousViewport))) return false;
    DWORD block;
    if (FAILED(d3d8::MethodAt<StateBlockFn>(device, kCreateStateBlock)(device, kAllState, &block))) return false;
    bool drawn = false;
    if (SUCCEEDED(d3d8::MethodAt<DeviceFn>(device, kBeginScene)(device))) {
        const d3d8::Viewport viewport{0, 0, width, height, 0.0f, 1.0f};
        const auto setRender = d3d8::MethodAt<RenderStateFn>(device, kSetRenderState);
        const auto setStage = d3d8::MethodAt<StageStateFn>(device, kSetStageState);
        const auto setTexture = d3d8::MethodAt<SetTextureFn>(device, kSetTexture);
        const auto setVertex = d3d8::MethodAt<DeviceWordFn>(device, kSetVertexShader);
        const auto draw = d3d8::MethodAt<DrawPrimitiveFn>(device, kDrawPrimitiveUP);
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

        struct TextureVertex { float x, y, z, rhw, u, v; };
        const float left = static_cast<float>(panel.left) - 0.5f;
        const float top = static_cast<float>(panel.top) - 0.5f;
        const float right = left + static_cast<float>(kPanelWidth * panel.scale);
        const float bottom = top + static_cast<float>(kPanelHeight * panel.scale);
        const TextureVertex vertices[] = {{left, top, 0, 1, 0, 0}, {right, top, 0, 1, 1, 0},
                                          {left, bottom, 0, 1, 0, 1}, {right, bottom, 0, 1, 1, 1}};
        setTexture(device, 0, g_page.texture);
        setVertex(device, kTransformed | kOneUV);
        drawn = SUCCEEDED(draw(device, kTriangleStrip, 2, vertices, sizeof(TextureVertex)));
        if (g_page.mouseSeen) {
            struct ColorVertex { float x, y, z, rhw; DWORD color; };
            const float x = static_cast<float>(g_page.cursorX);
            const float y = static_cast<float>(g_page.cursorY);
            const float size = static_cast<float>(16 * panel.scale);
            constexpr DWORD white = 0xffebf3fa;
            const ColorVertex marker[] = {{x, y, 0, 1, white}, {x + size * 0.7f, y + size * 0.7f, 0, 1, white},
                                          {x, y + size, 0, 1, white}};
            setTexture(device, 0, nullptr);
            setVertex(device, kTransformed | kDiffuse);
            setStage(device, 0, 2, 0);  // Color and alpha from vertex diffuse.
            setStage(device, 0, 5, 0);
            draw(device, kTriangleList, 1, marker, sizeof(ColorVertex));
        }
        d3d8::MethodAt<DeviceFn>(device, kEndScene)(device);
    }
    const HRESULT restored = d3d8::MethodAt<DeviceWordFn>(device, kApplyStateBlock)(device, block);
    // Restore the proxy's tracked viewport as well as the device's state-block values.
    const HRESULT viewportRestored = d3d8::MethodAt<d3d8::SetViewport>(device, d3d8::kSetViewport)(device,
                                                                                                &previousViewport);
    d3d8::MethodAt<DeviceWordFn>(device, kDeleteStateBlock)(device, block);
    return drawn && SUCCEEDED(restored) && SUCCEEDED(viewportRestored);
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

void Change(const FixContext& context, int row, int direction) {
    switch (row) {
        case FrameLimit: ApplyFps(context, StepFps(GetFrameLimit(), direction)); break;
        case Defaults: ApplyFps(context, 0); break;
        case ClosePanel: Close(context); break;
    }
}

void BeforePresent(const FixContext& context, void* device, HWND window, unsigned width, unsigned height) {
    if (!g_inputReady.load() || !width || !height) return;
    UpdateMessageHook(context, window);
    const HWND foreground = GetForegroundWindow();
    const bool focused = window && (foreground == window || foreground == GetAncestor(window, GA_ROOT));
    auto capture = g_capture.load(std::memory_order_relaxed);
    const unsigned messages = g_messageEdges.exchange(0, std::memory_order_relaxed);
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

    const double scale = std::min(width / 620.0, height / 465.0);
    const PanelBounds panel{(width - kPanelWidth * scale) / 2.0, (height - kPanelHeight * scale) / 2.0, scale};
    if (capture == Capture::Closed && (pressed & Toggle)) {
        g_mouseX.exchange(0);
        g_mouseY.exchange(0);
        g_wheel.exchange(0);
        g_page.cursorX = panel.left + 32 * scale;
        g_page.cursorY = panel.top + (kRowsTop + kRowHeight / 2) * scale;
        g_page.mouseSeen = false;
        g_page.selected = FrameLimit;
        g_page.status = L"";
        g_capture.store(Capture::Open, std::memory_order_relaxed);
        context.log("settings: page opened");
    }
    if (g_capture.load(std::memory_order_relaxed) != Capture::Open) return;

    const int selected = g_page.selected;
    if (pressed & Up) g_page.selected = (g_page.selected + RowCount - 1) % RowCount;
    if (pressed & Down) g_page.selected = (g_page.selected + 1) % RowCount;
    if (g_page.selected == FrameLimit) {
        if (pressed & Left) Change(context, FrameLimit, -1);
        if (pressed & Right) Change(context, FrameLimit, 1);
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
        if (pressed & (MouseLeft | MouseRight))
            Change(context, row, ((pressed & MouseRight) || (row == FrameLimit && x >= 294 && x < 384)) ? -1 : 1);
        if (row == FrameLimit && wheel) Change(context, row, wheel > 0 ? 1 : -1);
        break;
    }
    if (g_page.selected != selected) g_page.dirty = true;
    if (g_capture.load(std::memory_order_relaxed) == Capture::Open && !DrawPage(device, width, height, panel)) {
        context.log("settings: could not draw the page on the current Direct3D 8 device");
        Close(context);
    }
}

}  // namespace

const Fix kSettingsFix = {L"settings", nullptr, nullptr, SetupInput, BeforePresent, ReleasePage};

}  // namespace contracts
