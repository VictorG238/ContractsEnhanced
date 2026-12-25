#include "aspect.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>

#include "../common/code_patch.h"
#include "../common/game_build.h"
#include "fix.h"

namespace contracts {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr uintptr_t kCreateReturn = 0x5e3823;
constexpr uintptr_t kPacketFovCopy = 0x623a81;
constexpr uint8_t kPacketFovBytes[] = {
    0x8b, 0x4f, 0x58,                    // mov ecx, [edi+58h]   ZCAMERA angle
    0x89, 0x8e, 0x04, 0x01, 0x00, 0x00,  // mov [esi+104h], ecx  packet angle
};
// After the packet's vertical scale [esi+124h] is set: camera virtual +0x160 at 0x623aee, or 1.0 at 0x623b1f when
// camera flag 0x800000 is set (the gameplay camera takes this path, so its getter is not consulted).
constexpr uintptr_t kFrustumSlot = kGameplayCameraVtable + 0x184;  // 0x720934, holds kFrustumBuilder
constexpr uintptr_t kFrustumBuilder = 0x4378f0;
constexpr uintptr_t kLodHalfAngleAddress = 0x73d920;  // double, 8-byte aligned
constexpr uint64_t kLodHalfAngleBits = 0x3fe2d25680000000ull;
constexpr double kLodHalfAngle = 0.5881760120391846;
constexpr uintptr_t kPacketAspectHook = 0x623b25;
constexpr uint8_t kPacketAspectBytes[] = {
    0x8b, 0x4f, 0x6c,                    // mov ecx, [edi+6Ch]
    0x89, 0x8e, 0xf0, 0x00, 0x00, 0x00,  // mov [esi+0F0h], ecx
};
constexpr uintptr_t kSysInterfaceAddress = 0x79457c;  // exported g_pSysInterface (RVA 0x39457c)

std::atomic<int> g_fovPercent{kFovDefault};
std::atomic<bool> g_correct{false};
std::atomic<bool> g_fovPatched{false};
volatile LONG g_attempted = 0;

constexpr uint32_t kInvalidInput = 0xffffffffu;  // a NaN pattern no camera angle uses

uint32_t FloatBits(float value) {
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof bits);
    return bits;
}

float BitsFloat(uint32_t bits) {
    float value;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

}  // namespace

// The FOV stub caches the last gameplay angle it converted. Output is written before input, so a reader that sees
// the new input also sees its output; SetFovPercent invalidates the input.
extern "C" volatile uint32_t g_cameraFovInput = kInvalidInput;
extern "C" volatile uint32_t g_cameraFovOutput = 0;
extern "C" uintptr_t g_cameraFovReturn = kPacketFovCopy + sizeof kPacketFovBytes;
extern "C" uintptr_t g_gameplayCameraVtable = kGameplayCameraVtable;
// Vertical scale multiplier s for the gameplay camera's packet, which gives the picture the back buffer's proportions.
// The angle's tangent is scaled separately (HorizontalZoom).
extern "C" volatile float g_cameraAspectScale = 1.0f;
extern "C" uintptr_t g_cameraAspectReturn = kPacketAspectHook + sizeof kPacketAspectBytes;
// Gameplay camera packets built so far (render thread only): a mission's scene is being drawn while it advances.
extern "C" volatile LONG g_gameplayCameraPackets = 0;

// The last gameplay camera angle converted (radians, float bits), kept across field-of-view changes for the label.
volatile uint32_t g_authoredFovBits = kInvalidInput;

namespace {
// How much wider the back buffer is than 16:9, with the proportion correction on; 1 up to 16:9 and without it.
volatile float g_screenWidening = 1.0f;

// Field of view as tangent factors against the lens the engine would use. 100% keeps the authored angle across the
// screen up to 16:9; the proportion correction then shows less height instead of stretching the picture. Wider screens
// keep the height of 16:9 and add the sides (Hor+): the authored angle would leave a 21:9 screen 56% of the 4:3 height.
// The builder's height is width·(H/W)·helper·s, so the vertical factor against the stock lens is the horizontal one
// times s. Full Hor+ from 4:3 (133% at 16:9) was the default for a short time; the owner found it too wide.
double HorizontalZoom(int percent) { return percent / 100.0 * g_screenWidening; }
double HorizontalZoom() { return HorizontalZoom(GetFovPercent()); }
double VerticalZoom() { return HorizontalZoom() * g_cameraAspectScale; }
}  // namespace

// Converts a gameplay camera angle (radians, float bits) to the panel's field of view and caches it. The packet's
// vertical scale is multiplied by s separately, so the angle's tangent carries the horizontal factor.
extern "C" uint32_t __cdecl ScaleCameraFov(uint32_t inputBits) {
    const double input = BitsFloat(inputBits);
    const double horizontal = HorizontalZoom();
    uint32_t outputBits = inputBits;
    if (horizontal != 1.0 && input > 0.0 && input < kPi) {
        const double scaled = 2.0 * std::atan(std::tan(input / 2.0) * horizontal);
        outputBits = FloatBits(static_cast<float>(scaled));
    }
    g_cameraFovOutput = outputBits;
    g_cameraFovInput = inputBits;
    g_authoredFovBits = inputBits;
    return outputBits;
}

// Replaces the packet's angle copy (EDI = camera, ESI = packet). Only ZHM2CameraClass, the gameplay camera, is
// changed. A cached angle is copied with integer moves; a new angle is converted by ScaleCameraFov with the full
// x87/SSE state saved and a clean environment, like the timer stub. ECX is overwritten by the original code anyway;
// EAX, EDX, the stack and the FPU are restored, and the original code sets the flags again before reading them.
extern "C" __declspec(naked) void CameraFovStub() {
    __asm {
        mov ecx, [edi]
        cmp ecx, g_gameplayCameraVtable
        mov ecx, [edi+58h]
        jne store
        inc g_gameplayCameraPackets  // flags are set again by the next cmp
        cmp ecx, g_cameraFovInput
        jne convert
        mov ecx, g_cameraFovOutput
    store:
        mov [esi+104h], ecx
        jmp dword ptr [g_cameraFovReturn]
    convert:
        push eax
        push edx
        push ebp
        mov ebp, esp
        sub esp, 528
        and esp, -16
        fxsave [esp]
        fninit
        push 1F80h
        ldmxcsr [esp]
        add esp, 4
        push ecx
        call ScaleCameraFov
        add esp, 4
        fxrstor [esp]
        mov esp, ebp
        pop ebp
        pop edx
        mov ecx, eax
        pop eax
        jmp store
    }
}

// Nonzero while the gameplay packet differs from the camera: a field of view other than 100% or a proportion scale.
extern "C" volatile LONG g_cameraPacketAdjust = 0;

namespace {
// Level of detail. The culling setup 0x6c04f0 divides tan(packet angle / 2) by tan of the half-angle double at
// 0x73d920 (0.588176 rad = 33.70°, half the first mission's 67.40°; read only at 0x6c055e). The ratio scales object
// distances for the detail buckets, so a widened packet angle made distant scenery coarser or dropped it: the
// buildings missing beyond the fence at the screen edges in the tester's rain mission while the fence itself was
// drawn. The double is widened by the same factor as the gameplay angle's tangent, which keeps the stock ratio.
std::atomic<bool> g_lodPatched{false};

double LodHalfAngle(double widening) { return std::atan(std::tan(kLodHalfAngle) * widening); }

void RefreshLodHalfAngle() {
    if (!g_lodPatched.load(std::memory_order_relaxed)) return;
    const double angle = LodHalfAngle(HorizontalZoom());  // the packet angle's tangent factor
    LONG64 bits;
    std::memcpy(&bits, &angle, sizeof bits);
    auto* target = reinterpret_cast<volatile LONG64*>(kLodHalfAngleAddress);
    DWORD old = 0, ignored = 0;
    if (!VirtualProtect(const_cast<LONG64*>(target), sizeof bits, PAGE_READWRITE, &old)) return;
    InterlockedExchange64(target, bits);  // aligned: the x87 load at 0x6c055e never sees half a value
    VirtualProtect(const_cast<LONG64*>(target), sizeof bits, old, &ignored);
}

void RefreshPacketAdjust() {
    g_cameraPacketAdjust = GetFovPercent() != kFovDefault || FloatBits(g_cameraAspectScale) != FloatBits(1.0f);
    RefreshLodHalfAngle();
}
}  // namespace

// The gameplay camera's frustum builder (vtable 0x7207b0 slot +0x184 = 0x4378f0, thiscall, six arguments, ret 0x18)
// stores its own angle at +0x58 and six camera-space planes in the container at +0x74: plane count at +0, active
// count at +4, active indices from +8, plane i at +0x38 + 16·i, each normalized on insert (0x623880). The packet
// copies its planes from there (0x623960 at 0x623ac8), but other visibility passes read the camera's planes directly:
// with only the packet widened, scenery past the 4:3 tangent (x > 1680 of 1920 at 16:9) was still culled in the
// tester's rain mission. The wrapper below lets the builder run unchanged, then widens these planes.
extern "C" uintptr_t g_cameraFrustumBuild = kFrustumBuilder;
std::atomic<bool> g_frustumPatched{false};

// Stretching camera space by kx, ky turns a plane (nx, ny, nz, d) into (nx/kx, ny/ky, nz, d); near and far are
// unchanged. Each plane is normalized again, as the builder leaves it, for consumers that test sphere distances.
void WidenPlanes(uint8_t* planes, uint32_t count, float kx, float ky, bool normalize) {
    for (uint32_t i = 0; i < count; ++i) {
        float p[4];
        uint8_t* plane = planes + i * 16;
        std::memcpy(p, plane, sizeof p);
        p[0] /= kx;
        p[1] /= ky;
        if (normalize) {
            const float length = std::sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
            if (length > 0.0f)
                for (float& value : p) value /= length;
        }
        std::memcpy(plane, p, sizeof p);
    }
}

// Portal frustum. The packet copies the camera's normalized screen mapping ([camera+0x54] = 0.5/tan(angle/2) ->
// [packet+0x108], [camera+0x3c] -> [packet+0x110], 0x623a8a..0x623ac2), built for the authored angle. Its
// screen-to-camera method 0x623f20 (thiscall: out vec3 with z set, in 2D screen point; ret 8) gives
// x = sx·z/[+0x108], y = -sy·z/([+0x108]·[+0x110]). The portal clip 0x6c22e0 (called at 0x6c1222) unprojects the
// four corners of an opening's screen rectangle with it, at z = 0.1 (call at 0x6c234b) and at [packet+0x100] (call
// at 0x6c23d0), and builds the opening's planes from them (0x6c1480). With the stock mapping the screen edge stays
// at the authored angle, so rooms seen through an opening were cut at the stock edge under a wider view (`CONFIRMED`
// in the game, rain mission: the building beyond the fence). Those two calls go to PortalScreenToCamera, which widens
// the result by the view's factors. The HUD converts its screen positions with the same method from its own call
// sites (0x588847, 0x5888f5, 0x588f18, 0x589a1c, 0x58b109), so it keeps the stock mapping (`CONFIRMED` in the game:
// widening the camera's own mapping squashed the HUD panels under HudProjection, and dropping HudProjection lost the
// text, which is placed without it). A probe on the camera's virtual mapping methods (vtable +0x188..+0x190) saw no
// calls in 8640 frames: the engine reads the packet's copy.
constexpr uintptr_t kPacketScreenToCamera = 0x623f20;
constexpr uintptr_t kPortalUnprojectNear = 0x6c234b, kPortalUnprojectFar = 0x6c23d0;

// Only the gameplay camera's packet carries the angle the FOV stub produced; only widening is applied (a narrower
// axis keeps the stock mapping, which is then wider than the view and culls nothing visible).
void WidenPortalPoint(const uint8_t* packet, float* out) {
    uint32_t angle;
    std::memcpy(&angle, packet + 0x104, sizeof angle);
    if (angle == 0 || angle != g_cameraFovOutput) return;  // 0: the FOV stub has converted nothing yet
    const auto kx = static_cast<float>(HorizontalZoom()), ky = static_cast<float>(VerticalZoom());
    if (kx > 1.0f) out[0] *= kx;
    if (ky > 1.0f) out[1] *= ky;
}

void __fastcall PortalScreenToCamera(const uint8_t* packet, void* edx, float* out, const float* in) {
    reinterpret_cast<void(__fastcall*)(const uint8_t*, void*, float*, const float*)>(kPacketScreenToCamera)(
        packet, edx, out, in);
    WidenPortalPoint(packet, out);
}

extern "C" void __cdecl AdjustCameraFrustum(uint8_t* camera) {
    constexpr size_t kContainer = 0x74, kContainerPlanes = 0x38;
    constexpr uint32_t kMaxPlanes = 12;  // index slots +8..+0x37
    const auto ky = static_cast<float>(VerticalZoom());
    const auto kx = static_cast<float>(HorizontalZoom());
    uint32_t count;
    std::memcpy(&count, camera + kContainer, sizeof count);
    WidenPlanes(camera + kContainer + kContainerPlanes, std::min(count, kMaxPlanes), kx, ky, true);
}

// Replaces the gameplay camera's vtable entry: calls the original builder with the six arguments and ECX = camera,
// then, while an adjustment is active, widens its planes with every general register and the x87/SSE state saved.
extern "C" __declspec(naked) void CameraFrustumStub() {
    __asm {
        push ebp
        mov ebp, esp
        push ecx
        push dword ptr [ebp+1Ch]
        push dword ptr [ebp+18h]
        push dword ptr [ebp+14h]
        push dword ptr [ebp+10h]
        push dword ptr [ebp+0Ch]
        push dword ptr [ebp+8]
        call dword ptr [g_cameraFrustumBuild]  // thiscall, pops its six arguments
        mov ecx, [ebp-4]
        cmp g_cameraPacketAdjust, 0
        je done
        pushad
        mov ebx, esp
        sub esp, 528
        and esp, -16
        fxsave [esp]
        fninit
        push 1F80h
        ldmxcsr [esp]
        add esp, 4
        push ecx
        call AdjustCameraFrustum
        add esp, 4
        fxrstor [esp]
        mov esp, ebx
        popad
    done:
        mov esp, ebp
        pop ebp
        ret 18h
    }
}

// Matches the packet to its widened angle: [packet+0x124] gets the proportion scale. Its clip planes (+0x30, count in
// the low 30 bits of +0x134, camera space, turned into world planes after 0x623b8d and normalized there) are copied
// from the camera, so they are already widened when the frustum wrapper is installed; otherwise they are widened here.
extern "C" void __cdecl AdjustGameplayPacket(uint8_t* packet) {
    constexpr size_t kPlanes = 0x30, kPlaneCount = 0x134, kVerticalScale = 0x124;
    constexpr uint32_t kMaxPlanes = (0x104 - kPlanes) / 16;  // the planes end at the packet's angle
    const float scale = g_cameraAspectScale;
    const auto ky = static_cast<float>(VerticalZoom());
    const auto kx = static_cast<float>(HorizontalZoom());
    float vertical;
    std::memcpy(&vertical, packet + kVerticalScale, sizeof vertical);
    vertical *= scale;
    std::memcpy(packet + kVerticalScale, &vertical, sizeof vertical);
    if (g_frustumPatched.load(std::memory_order_relaxed)) return;
    uint32_t count;
    std::memcpy(&count, packet + kPlaneCount, sizeof count);
    WidenPlanes(packet + kPlanes, std::min(count & 0x3fffffff, kMaxPlanes), kx, ky, false);
}

// Runs before the two instructions at 0x623b25 (EDI = camera, ESI = packet), after the vertical scale and the clip
// planes are in place. Only the gameplay camera with an active adjustment calls AdjustGameplayPacket, with every
// general register and the full x87/SSE state saved and a clean environment. The original code sets the flags again
// (0x623b40) before reading them.
extern "C" __declspec(naked) void CameraAspectStub() {
    __asm {
        mov ecx, [edi]
        cmp ecx, g_gameplayCameraVtable
        jne done
        cmp g_cameraPacketAdjust, 0
        je done
        pushad
        mov ebp, esp
        sub esp, 528
        and esp, -16
        fxsave [esp]
        fninit
        push 1F80h
        ldmxcsr [esp]
        add esp, 4
        push esi
        call AdjustGameplayPacket
        add esp, 4
        fxrstor [esp]
        mov esp, ebp
        popad
    done:
        mov ecx, [edi+6Ch]
        mov [esi+0F0h], ecx
        jmp dword ptr [g_cameraAspectReturn]
    }
}

double FovDegrees(int percent) {
    const uint32_t bits = g_authoredFovBits;  // the gameplay camera's own angle, radians, last converted
    const double seen = bits == kInvalidInput ? 0.0 : BitsFloat(bits);
    const double authored = seen > 0.0 && seen < kPi ? seen : kBaseFovXDeg * kPi / 180.0;
    return 2.0 * std::atan(std::tan(authored / 2.0) * HorizontalZoom(percent)) * 180.0 / kPi;
}

float AspectScale(unsigned width, unsigned height) {
    if (!width || !height) return 1.0f;
    // The helper treats a width of three or two heights as a triple or dual monitor and uses one screen.
    if (width / 3 >= height) width /= 3;
    if (width / 2 >= height) width /= 2;
    return static_cast<float>(4.0 / 3.0 * height / width);
}

int GetFovPercent() { return g_fovPercent.load(std::memory_order_relaxed); }

void SetFovPercent(int percent) {
    g_fovPercent.store(std::clamp(percent, kFovMin, kFovMax), std::memory_order_relaxed);
    g_cameraFovInput = kInvalidInput;  // the next gameplay packet converts its angle again
    RefreshPacketAdjust();
}

bool CameraFovAvailable() { return g_fovPatched.load(std::memory_order_relaxed); }

uint32_t GameplayCameraPackets() { return static_cast<uint32_t>(g_gameplayCameraPackets); }

bool AspectCorrectionEnabled() { return g_correct.load(std::memory_order_relaxed); }

void SetCameraScreen(unsigned helperWidth, unsigned helperHeight, unsigned width, unsigned height) {
    const float scale = AspectScale(helperWidth, helperHeight);
    const float widening = std::max(1.0f, static_cast<float>(9.0 / 16.0 * width / height));
    if (FloatBits(g_cameraAspectScale) == FloatBits(scale) && FloatBits(g_screenWidening) == FloatBits(widening)) return;
    g_cameraAspectScale = scale;
    g_screenWidening = widening;
    g_cameraFovInput = kInvalidInput;  // the angle conversion includes the horizontal widening
    RefreshPacketAdjust();
}

void SetAspectBackBuffer(unsigned width, unsigned height) {
    if (!AspectCorrectionEnabled() || !width || !height) return SetCameraScreen(4, 3, 4, 3);  // the stock lens
    // Same inputs as the helper: fullscreen byte [g_pSysInterface+0x5c] selects the back buffer, otherwise the
    // full-screen work area. Only read once the hash-gated patch is installed.
    const auto system = *reinterpret_cast<const uint8_t* const*>(kSysInterfaceAddress);
    if (!system || system[0x5c] != 0) return SetCameraScreen(width, height, width, height);
    SetCameraScreen(static_cast<unsigned>(GetSystemMetrics(SM_CXFULLSCREEN)),
                    static_cast<unsigned>(GetSystemMetrics(SM_CYFULLSCREEN)), width, height);
}

namespace {

bool Initialize(const FixContext& context) {
    g_correct.store(context.Enabled(L"aspect"), std::memory_order_relaxed);
    // The settings panel stores the field of view. Without the panel the original angle stays in effect.
    const int fov = context.Enabled(L"settings")
                        ? static_cast<int>(GetPrivateProfileIntW(L"settings", L"FovPercent", kFovDefault,
                                                                 context.iniPath))
                        : kFovDefault;
    SetFovPercent(fov);
    context.log("aspect: %s, field of view %d%%",
                AspectCorrectionEnabled() ? "proportion correction enabled" : "stock lens", GetFovPercent());
    return true;
}

}  // namespace

// Points the gameplay camera's frustum slot at the wrapper: an aligned pointer in a read-only vtable, swapped
// atomically only while it still holds the original builder, so no thread can read a torn entry. Returns a literal
// diagnostic, or null on success (then the packet's planes are left to the camera).
const char* PatchFrustumSlot(volatile LONG* slot, uintptr_t original, uintptr_t wrapper) {
    if (reinterpret_cast<uintptr_t>(slot) % sizeof(LONG)) return "slot not aligned";
    MEMORY_BASIC_INFORMATION info{};
    if (!VirtualQuery(const_cast<LONG*>(slot), &info, sizeof info) || info.State != MEM_COMMIT)
        return "slot not mapped";
    if (static_cast<uintptr_t>(*slot) != original) return "slot does not hold the original builder";
    DWORD old = 0;
    if (!VirtualProtect(const_cast<LONG*>(slot), sizeof(LONG), PAGE_READWRITE, &old)) return "protection change refused";
    const bool swapped = InterlockedCompareExchange(slot, static_cast<LONG>(wrapper), static_cast<LONG>(original)) ==
                         static_cast<LONG>(original);
    DWORD ignored = 0;
    VirtualProtect(const_cast<LONG*>(slot), sizeof(LONG), old, &ignored);
    if (!swapped) return "slot changed during the write";
    g_frustumPatched.store(true, std::memory_order_relaxed);
    return nullptr;
}

namespace {

// Same gate as the timer: the renderer's first Direct3DCreate8 call, outside the loader lock.
void OnDirect3DCreate(const FixContext& context, uintptr_t caller) {
    if (caller != kCreateReturn || InterlockedCompareExchange(&g_attempted, 1, 0) != 0) return;
    if (!IsSupportedGameExecutable()) {
        context.log("aspect: executable base or SHA-256 differs; camera patches unavailable");
        return;
    }
    // The packet stub first: a widened angle without its clip planes would leave the new sides culled.
    if (const char* error = WriteJump(reinterpret_cast<uint8_t*>(kPacketAspectHook), kPacketAspectBytes,
                                      sizeof kPacketAspectBytes, reinterpret_cast<const void*>(&CameraAspectStub))) {
        context.log("aspect: camera packet unavailable: %s", error);
        return;
    }
    if (const char* error = WriteJump(reinterpret_cast<uint8_t*>(kPacketFovCopy), kPacketFovBytes,
                                      sizeof kPacketFovBytes, reinterpret_cast<const void*>(&CameraFovStub))) {
        context.log("aspect: field of view unavailable: %s", error);
        return;
    }
    g_fovPatched.store(true, std::memory_order_relaxed);
    context.log("aspect: ZHM2CameraClass field of view and clip planes enabled (Steam 1.0.0.175)");
    if (const char* error = PatchFrustumSlot(reinterpret_cast<volatile LONG*>(kFrustumSlot), kFrustumBuilder,
                                             reinterpret_cast<uintptr_t>(&CameraFrustumStub))) {
        context.log("aspect: camera frustum unavailable (%s); widening only the packet's planes", error);
    } else {
        context.log("aspect: ZHM2CameraClass frustum planes widened at the camera");
        // `call 0x623f20` at both sites (E8 + rel32 to the packet's screen-to-camera method).
        static constexpr uint8_t kNearCall[] = {0xe8, 0xd0, 0x1b, 0xf6, 0xff};
        static constexpr uint8_t kFarCall[] = {0xe8, 0x4b, 0x1b, 0xf6, 0xff};
        const auto portal = reinterpret_cast<const void*>(&PortalScreenToCamera);
        const char* portalError = WriteCall(reinterpret_cast<uint8_t*>(kPortalUnprojectNear), kNearCall, portal);
        if (!portalError) portalError = WriteCall(reinterpret_cast<uint8_t*>(kPortalUnprojectFar), kFarCall, portal);
        if (portalError)
            context.log("aspect: portal frustum unavailable (%s); openings keep the authored angle", portalError);
        else
            context.log("aspect: portal frustum widened with the camera");
    }
    uint64_t lodBits = 0;
    std::memcpy(&lodBits, reinterpret_cast<const void*>(kLodHalfAngleAddress), sizeof lodBits);
    if (lodBits == kLodHalfAngleBits) {
        g_lodPatched.store(true, std::memory_order_relaxed);
        RefreshLodHalfAngle();
        context.log("aspect: level-of-detail half-angle follows the widened camera");
    } else {
        context.log("aspect: level-of-detail half-angle differs; distant detail keeps the widened ratio");
    }
    if (AspectCorrectionEnabled()) context.log("aspect: ZHM2CameraClass proportion correction enabled");
}

// Not a matrix change: the projection callback is where the proxy reports the current back buffer, which sets the
// engine-side scale. Every pass, including skinned meshes built from the engine's own matrix, then agrees.
bool OnProjection(d3d8::Matrix&, const d3d8::Viewport&, unsigned width, unsigned height) {
    if (g_fovPatched.load(std::memory_order_relaxed) && AspectCorrectionEnabled()) SetAspectBackBuffer(width, height);
    return false;
}

}  // namespace

bool HudProjection(const d3d8::Matrix& current, unsigned width, unsigned height, d3d8::Matrix& projection) {
    const float scale = g_cameraAspectScale;
    const auto vertical = static_cast<float>(VerticalZoom()), horizontal = static_cast<float>(HorizontalZoom());
    if (!g_fovPatched.load(std::memory_order_relaxed) || !AspectCorrectionEnabled() || !width || !height ||
        (scale == 1.0f && horizontal == 1.0f) || current.m[0][0] <= 0.0f)
        return false;
    // Only the corrected gameplay lens has the back buffer's proportions; menus and other cameras keep a 4:3 lens.
    const double ratio = current.m[1][1] / current.m[0][0];
    const double screen = static_cast<double>(width) / height;
    if (std::fabs(ratio / screen - 1.0) > 1e-3) return false;
    // Undo the field of view: the tangents were multiplied by HorizontalZoom and VerticalZoom.
    projection = current;
    projection.m[0][0] *= horizontal;
    projection.m[1][1] *= vertical;
    return true;
}

// The HUD meters, action menu and item box are camera-space quads drawn with the gameplay lens. They keep the stock
// lens, so they sit at the screen edges as in the original game instead of the 4:3 edges, stretched the same way.
extern const Fix kAspectFix = {L"aspect", Initialize,   nullptr, OnDirect3DCreate, nullptr,
                               nullptr,   OnProjection, nullptr, HudProjection};

}  // namespace contracts
