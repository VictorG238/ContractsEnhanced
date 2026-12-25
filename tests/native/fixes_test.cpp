#include "../../src/common/code_patch.h"
#include "../../src/common/game_ini.h"
#include "../../src/fixes/framelimit.h"
#include "../../src/fixes/fix.h"
#include "../../src/fixes/aspect.h"
#include "../../src/fixes/glow.h"
#include "../../src/fixes/menulight.h"
#include "../../src/fixes/smoke.h"
#include "../../src/fixes/splash.h"
#include "../../src/fixes/indoorrain.h"
#include "../../src/fixes/menuscale.h"
#include "../../src/fixes/scroll.h"
#include "../../src/fixes/textures.h"
#include "../../src/fixes/twosided.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

extern "C" void CameraFovStub();
extern "C" void CameraAspectStub();
extern "C" void CameraFrustumStub();
extern "C" uintptr_t g_rainChoiceReturn;
extern "C" uintptr_t g_cameraFovReturn;
extern "C" uintptr_t g_cameraAspectReturn;
extern "C" uintptr_t g_cameraFrustumBuild;
extern "C" volatile float g_cameraAspectScale;
extern "C" volatile uint32_t g_cameraFovOutput;
#include <atomic>
namespace contracts {
extern std::atomic<bool> g_frustumPatched;
}

// The first mission's camera-space planes as the game builds them: near, far, left, right, bottom, top.
const float kLoggedPlanes[6][4] = {{0, 0, 1, -1},          {0, 0, -1, 30000},       {-0.8320f, 0, 0.5548f, 0},
                                   {0.8320f, 0, 0.5548f, 0}, {0, -0.8816f, 0.4720f, 0}, {0, 0.8816f, 0.4720f, 0}};
int g_builderArgs[6] = {};

// Replica of the frustum builder 0x4378f0 (thiscall, six stack arguments, ret 0x18): fills the plane container at
// +0x74 like 0x623860/0x623880 (count, active count, indices from +8, plane i at +0x38 + 16·i).
void __fastcall ReplicaFrustumBuild(uint8_t* camera, void*, int a, int b, int c, int d, int e, int f) {
    const int args[6] = {a, b, c, d, e, f};
    std::memcpy(g_builderArgs, args, sizeof args);
    uint8_t* container = camera + 0x74;
    const uint32_t count = 6;
    std::memcpy(container, &count, 4);
    std::memcpy(container + 4, &count, 4);
    for (uint32_t i = 0; i < count; ++i) std::memcpy(container + 8 + 4 * i, &i, 4);
    std::memcpy(container + 0x38, kLoggedPlanes, sizeof kLoggedPlanes);
    // Perspective screen mapping as 0x437a3e/0x437ab2 write it: 1/aspect and 0.5/tan(angle/2), tangent 0.5548/0.8320.
    const float aspect = 1.0f, scale = 0.5f * 0.8320f / 0.5548f;
    std::memcpy(camera + 0x3c, &aspect, 4);
    std::memcpy(camera + 0x54, &scale, 4);
}
using FrustumBuild = void(__fastcall*)(uint8_t*, void*, int, int, int, int, int, int);

// Replicas of the game's packet-constructor sites at 0x623a81 and 0x623b25, each followed by the instruction the
// stub returns to.
extern "C" __declspec(naked) void PacketFovReplica() {
    __asm {
        mov ecx, [edi+58h]
        mov [esi+104h], ecx
        ret
    }
}

extern "C" __declspec(naked) void PacketAspectReplica() {
    __asm {
        mov ecx, [edi+6Ch]
        mov [esi+0F0h], ecx
        ret
    }
}

// A call site like 0x6c234b: `call rel32` then return, to check WriteCall.
extern "C" __declspec(noinline) int __cdecl CallTargetOne() { return 1; }
extern "C" __declspec(noinline) int __cdecl CallTargetTwo() { return 2; }
extern "C" __declspec(naked) void CallSiteReplica() {
    __asm {
        call CallTargetOne
        ret
    }
}

// Replica of the renderer's choice at 0x5ef760 for a DXT3 texture and at 0x5ef790 for a DXT1 one, which joins the first
// at its test. The byte at +6Dh of the options is DisableDXT. Returns 1 for a texture that stays compressed.
extern "C" __declspec(naked) int __cdecl TextureChoiceReplica(const void* /*options*/, int /*dxt1*/) {
    __asm {
        mov edx, [esp+4]
        mov ecx, edx
        cmp dword ptr [esp+8], 0
        jne dxt1Texture
        mov al, byte ptr [edx+6Dh]
    joined:
        test al, al
        jne unpack
        mov eax, 1
        ret
    dxt1Texture:
        mov al, byte ptr [ecx+6Dh]
        jmp joined
    unpack:
        xor eax, eax
        ret
    }
}

// Replica of the splash routine's tables at 0x5d9bde and 0x5d9ec2: the four corners' offsets from the centre (x, y, z),
// then their places in the picture (u, v). EDI receives the 20 floats.
extern "C" __declspec(naked) void SplashTablesReplica() {
    __asm {
        push ebx
        push esi
        sub esp, 1D0h
        xor ebx, ebx
        mov dword ptr [esp+0DCh], 0BF000000h
        mov dword ptr [esp+0E0h], 0BF000000h
        mov dword ptr [esp+0E4h], ebx
        mov dword ptr [esp+0E8h], 3F000000h
        mov dword ptr [esp+0ECh], 0BF000000h
        mov dword ptr [esp+0F0h], ebx
        mov dword ptr [esp+0F4h], 3F000000h
        mov dword ptr [esp+0F8h], 3F000000h
        mov dword ptr [esp+0FCh], ebx
        mov dword ptr [esp+100h], 0BF000000h
        mov dword ptr [esp+104h], 3F000000h
        mov dword ptr [esp+108h], ebx
        mov dword ptr [esp+1B0h], 0
        mov dword ptr [esp+1B4h], 0
        mov dword ptr [esp+1B8h], 3F800000h
        mov dword ptr [esp+1BCh], 0
        mov dword ptr [esp+1C0h], 3F800000h
        mov dword ptr [esp+1C4h], 3F800000h
        mov dword ptr [esp+1C8h], 0
        mov dword ptr [esp+1CCh], 3F800000h
        lea esi, [esp+0DCh]
        mov ecx, 12
        rep movsd
        lea esi, [esp+1B0h]
        mov ecx, 8
        rep movsd
        add esp, 1D0h
        pop esi
        pop ebx
        ret
    }
}

// Replica of the rain's choice of routine at 0x5d88c0. EAX receives 1 for the vertex-shader routine, 0 for the shared
// one.
extern "C" __declspec(naked) void RainChoiceReplica() {
    __asm {
        mov al, [esi+13B0h]
        test al, al
        je shared
        mov eax, 1
        ret
    shared:
        xor eax, eax
        ret
    }
}

namespace {

uint8_t* CodeOf(void (*function)()) {
    auto* code = reinterpret_cast<uint8_t*>(function);
    if (code[0] == 0xe9) {  // incremental-link thunk
        int32_t relative;
        std::memcpy(&relative, code + 1, sizeof relative);
        code += 5 + relative;
    }
    return code;
}

template <typename T>
T Field(const uint8_t* object, size_t offset) {
    T value;
    std::memcpy(&value, object + offset, sizeof value);
    return value;
}

template <typename T>
void SetField(uint8_t* object, size_t offset, T value) {
    std::memcpy(object + offset, &value, sizeof value);
}

// Runs the (patched) replica with the engine's register contract: EDI = camera, ESI = packet. Not inlined, so the
// optimizer cannot assume the assembly leaves the packet unchanged.
__declspec(noinline) void RunPacketCopy(const void* site, void* camera, void* packet) {
    __asm {
        push esi
        push edi
        mov edi, camera
        mov esi, packet
        call site
        pop edi
        pop esi
    }
}

// Same contract, with XMM0 loaded before the call and read back after it in one assembly block.
__declspec(noinline) float RunKeepingXmm0(const void* site, void* camera, void* packet, float value) {
    float result;
    __asm {
        push esi
        push edi
        movss xmm0, value
        mov edi, camera
        mov esi, packet
        call site
        movss result, xmm0
        pop edi
        pop esi
    }
    return result;
}

struct SplashTables {
    float corner[4][3];
    float picture[4][2];
};

__declspec(noinline) void RunSplashTables(const void* site, SplashTables* tables) {
    __asm {
        push edi
        mov edi, tables
        call site
        pop edi
    }
}

// ESI = renderer, EDI = the rain's parameters, as in the game.
__declspec(noinline) int RunRainChoice(const void* site, const void* renderer, const void* rain) {
    int choice;
    __asm {
        push esi
        push edi
        mov esi, renderer
        mov edi, rain
        call site
        mov choice, eax
        pop edi
        pop esi
    }
    return choice;
}

int failures = 0;

void NoLog(const char*, ...) {}

void Check(bool condition, const char* description) {
    if (condition) return;
    std::printf("FAIL: %s\n", description);
    ++failures;
}

}  // namespace

namespace contracts { extern const Fix kFrameLimitFix; }

int main() {
    using namespace contracts;
    Check(ParseMaxFps(L" 144 ") == 144, "fixed FPS with whitespace");
    Check(ParseMaxFps(L"-1") == kUnlimitedFps, "unlimited sentinel");
    Check(ParseMaxFps(L"0") == 0, "monitor refresh sentinel");
    Check(ParseMaxFps(L"1") == 15 && ParseMaxFps(L"4000") == 1000, "limits clamp");
    Check(ParseMaxFps(L"60fps") == 60 && ParseMaxFps(L"-100") == 60 && ParseMaxFps(L"") == 60,
          "malformed config uses the default");
    Check(ParseMaxFps(L"99999999999999999999") == 60, "integer overflow uses the default");
    Check(ResolveMaxFps(0, 144) == 144 && ResolveMaxFps(0, 1) == 60 && ResolveMaxFps(30, 144) == 30,
          "monitor rate and fallback");
    Check(!SetFrameLimit(60), "runtime FPS setter fails before initialization");
    const FixContext context{L"", NoLog};
    Check(kFrameLimitFix.initialize(context) && GetFrameLimit() == kUnlimitedFps,
          "settings can initialize an uncapped frame limiter");
    Check(SetFrameLimit(144) && GetFrameLimit() == 144 && SetFrameLimit(0) && GetFrameLimit() == 0,
          "fixed and monitor FPS selections are accepted at runtime");
    Check(!SetFrameLimit(14) && !SetFrameLimit(1001) && !SetFrameLimit(-2) && GetFrameLimit() == 0,
          "invalid live FPS selections leave the previous limit active");
    Check(SetFrameLimit(kUnlimitedFps) && GetFrameLimit() == kUnlimitedFps, "live pacing can be turned off");

    FramePacer pacer;
    Check(pacer.Advance(200, 20) == 0 && pacer.next == 220, "first frame never waits");
    Check(pacer.Advance(205, 20) == 15 && pacer.next == 240, "early frame waits until deadline");
    Check(pacer.Advance(246, 20) == 0 && pacer.next == 260, "small overrun keeps the schedule");
    Check(pacer.Advance(280, 20) == 0 && pacer.next == 300, "full overrun restarts the schedule");
    Check(pacer.Advance(290, 20) == 10 && pacer.next == 320, "recovered schedule paces again");
    Check(!kMenuScaleFix.initialize(context), "legacy menu scaling leaves the native camera active");

    Check(std::fabs(FovDegrees(100) - 67.40) < 1e-9 && std::fabs(FovDegrees(135) - 84.0) < 0.05,
          "before any gameplay camera, the label uses the first mission's authored 67.4 degrees");
    SetCameraScreen(1920, 1080, 1920, 1080);
    Check(std::fabs(FovDegrees(100) - 67.40) < 1e-9 && std::fabs(FovDegrees(135) - 84.0) < 0.05,
          "at 16:9 100% is the game's own angle across the screen");
    SetCameraScreen(3440, 1440, 3440, 1440);
    Check(std::fabs(FovDegrees(100) - 83.74) < 0.01, "at 21:9 100% adds the sides to the 16:9 view");
    SetCameraScreen(4, 3, 4, 3);
    SetFovPercent(500);
    Check(GetFovPercent() == kFovMax, "field of view clamps to 140%");
    SetFovPercent(10);
    Check(GetFovPercent() == kFovMin, "field of view clamps to 70%");
    // Builder and helper (0x5e64c0, 0x6cec10): m22/m11 = 1 / (0.75·w'/h' · H/W · scale), with w', h' the helper's
    // inputs after its triple/dual-monitor division. The result must be the back buffer's W/H.
    const auto ratio = [](unsigned w, unsigned h, unsigned W, unsigned H) {
        unsigned wh = w;
        if (wh / 3 >= h) wh /= 3;
        if (wh / 2 >= h) wh /= 2;
        return 1.0 / (0.75 * wh / h * double(H) / W * AspectScale(w, h));
    };
    Check(std::fabs(AspectScale(1920, 1080) - 0.75f) < 1e-6f && std::fabs(ratio(1920, 1080, 1920, 1080) - 16.0 / 9.0) < 1e-5,
          "fullscreen 16:9 gives 16:9 proportions");
    Check(std::fabs(ratio(2560, 1080, 2560, 1080) - 2560.0 / 1080.0) < 1e-5 &&
              std::fabs(ratio(5760, 1080, 5760, 1080) - 5760.0 / 1080.0) < 1e-5,
          "ultrawide and triple-width back buffers keep their proportions despite the helper's division");
    Check(std::fabs(ratio(1920, 1017, 1280, 720) - 1280.0 / 720.0) < 1e-5,
          "a window gets the proportions of its back buffer from the work-area helper inputs");
    Check(AspectScale(1024, 768) == 1.0f && AspectScale(0, 0) == 1.0f && std::fabs(ratio(1280, 1024, 1280, 1024) - 1.25) < 1e-5,
          "4:3 keeps the stock lens and 5:4 gets its own proportions");

    // WriteCall: a verified `call rel32` is pointed at another function, other bytes are refused.
    {
        uint8_t* callSite = CodeOf(&CallSiteReplica);
        uint8_t original[5];
        std::memcpy(original, callSite, sizeof original);
        const uint8_t notCall[5] = {0x90, 0x90, 0x90, 0x90, 0x90};
        uint8_t otherCall[5] = {0xe8, 0, 0, 0, 0};
        auto run = reinterpret_cast<int(__cdecl*)()>(callSite);
        Check(original[0] == 0xe8 && run() == 1, "the call replica calls its first target");
        Check(WriteCall(callSite, notCall, reinterpret_cast<const void*>(&CallTargetTwo)) != nullptr &&
                  WriteCall(callSite, otherCall, reinterpret_cast<const void*>(&CallTargetTwo)) != nullptr &&
                  std::memcmp(callSite, original, sizeof original) == 0,
              "WriteCall refuses bytes that are not this call");
        Check(WriteCall(callSite, original, reinterpret_cast<const void*>(&CallTargetTwo)) == nullptr &&
                  callSite[0] == 0xe8 && run() == 2,
              "WriteCall redirects the call and keeps it a call");
    }

    // Compressed textures: with DisableDXT the game unpacks both kinds, with the fix neither.
    {
        uint8_t* code = CodeOf(reinterpret_cast<void (*)()>(&TextureChoiceReplica));
        uint8_t* choice = code;
        while (std::memcmp(choice, "\x8a\x42\x6d", 3) != 0) ++choice;  // 0x5ef760 in the game
        uint8_t dxtOn[0x70]{}, dxtOff[0x70]{};
        dxtOff[0x6d] = 1;
        const auto kept = [&](const uint8_t* options) {
            return TextureChoiceReplica(options, 0) + 2 * TextureChoiceReplica(options, 1);
        };
        Check(kept(dxtOn) == 3 && kept(dxtOff) == 0, "the game unpacks its textures with DisableDXT");
        Check(KeepTexturesCompressed(code) != nullptr && kept(dxtOff) == 0, "texture code with other bytes is refused");
        Check(KeepTexturesCompressed(choice) == nullptr && kept(dxtOff) == 3 && kept(dxtOn) == 3,
              "textures stay compressed whatever DisableDXT says");
    }

    // The splash tables: only the lower corners move, up to the centre, and the picture is cut instead of squeezed.
    {
        uint8_t* code = CodeOf(&SplashTablesReplica);
        const auto find = [code](const char* instruction) {
            uint8_t* at = code;
            while (std::memcmp(at, instruction, 7) != 0) ++at;
            return at;
        };
        uint8_t* corners = find("\xc7\x84\x24\xe0\x00\x00\x00");  // the first corner's y, 0x5d9be9 in the game
        uint8_t* picture = find("\xc7\x84\x24\xb4\x01\x00\x00");  // the first corner's v, 0x5d9ecd in the game
        SplashTables before{}, after{};
        RunSplashTables(code, &before);
        const auto unstretched = [](const SplashTables& t) {
            for (int i = 0; i < 4; ++i)
                if (t.picture[i][0] != t.corner[i][0] + 0.5f || t.picture[i][1] != t.corner[i][1] + 0.5f) return false;
            return true;
        };
        Check(before.corner[0][1] == -0.5f && before.corner[1][1] == -0.5f && unstretched(before),
              "the game's splashes reach half their height below the surface");
        Check(CutSplashes(corners, code) != nullptr && CutSplashes(code, picture) != nullptr,
              "splash code with other bytes is refused");
        RunSplashTables(code, &after);
        Check(std::memcmp(&before, &after, sizeof before) == 0, "a refused splash patch leaves nothing half changed");
        const char* error = CutSplashes(corners, picture);
        RunSplashTables(code, &after);
        Check(!error && after.corner[0][1] == 0.0f && after.corner[1][1] == 0.0f && after.corner[2][1] == 0.5f &&
                  after.corner[3][1] == 0.5f && after.corner[0][0] == -0.5f && after.corner[1][0] == 0.5f &&
                  unstretched(after),
              "the splashes end at the surface with their upper half unchanged");
    }

    // The rain's choice of routine: with clip planes it takes the one that respects them.
    {
        uint8_t* site = CodeOf(&RainChoiceReplica);
        uint8_t shaders[0x13b1]{}, noShaders[0x13b1]{};
        shaders[0x13b0] = 1;
        const uint32_t planes = 6, none = 0;
        uint8_t clipped[0x24]{}, empty[0x24]{}, unclipped[0x24]{};
        SetField(clipped, 0x10, &planes);
        SetField(empty, 0x10, &none);
        Check(RunRainChoice(site, shaders, clipped) == 1, "the game draws clipped rain with the routine that ignores planes");
        Check(ClipRain(site + 1) != nullptr && RunRainChoice(site, shaders, clipped) == 1,
              "rain code with other bytes is refused");
        g_rainChoiceReturn = reinterpret_cast<uintptr_t>(site) + 6;
        const char* error = ClipRain(site);
        Check(!error && RunRainChoice(site, shaders, clipped) == 0, "rain with clip planes takes the shared routine");
        Check(RunRainChoice(site, shaders, empty) == 1 && RunRainChoice(site, shaders, unclipped) == 1,
              "rain without clip planes keeps its vertex shader");
        Check(RunRainChoice(site, noShaders, clipped) == 0 && RunRainChoice(site, noShaders, unclipped) == 0,
              "a renderer without vertex shaders keeps the shared routine");
    }

    // Engine patches, end to end on replicas of the packet-constructor sites inside this executable.
    uint8_t camera[0x80]{};
    uint8_t packet[0x140]{};
    const uint8_t wrong[9] = {};
    uint8_t* fovSite = CodeOf(&PacketFovReplica);
    constexpr uint8_t fovBytes[] = {0x8b, 0x4f, 0x58, 0x89, 0x8e, 0x04, 0x01, 0x00, 0x00};
    Check(std::memcmp(fovSite, fovBytes, sizeof fovBytes) == 0, "replica matches the game's angle copy bytes");
    Check(WriteJump(fovSite, wrong, sizeof wrong, reinterpret_cast<const void*>(&CameraFovStub)) != nullptr &&
              std::memcmp(fovSite, fovBytes, sizeof fovBytes) == 0,
          "the patch refuses different original bytes");
    g_cameraFovReturn = reinterpret_cast<uintptr_t>(fovSite) + sizeof fovBytes;
    Check(WriteJump(fovSite, fovBytes, sizeof fovBytes, reinterpret_cast<const void*>(&CameraFovStub)) == nullptr &&
              fovSite[0] == 0xe9 && fovSite[5] == 0x90 && fovSite[8] == 0x90,
          "the patch writes a jump padded with NOPs");
    // First-mission gameplay camera: m11=1.499437, about 67.4 degrees.
    const float authored = static_cast<float>(2.0 * std::atan(1.0 / 1.499437));
    const uint32_t authoredBits = Field<uint32_t>(reinterpret_cast<const uint8_t*>(&authored), 0);
    SetFovPercent(135);
    SetField<uintptr_t>(camera, 0, kGameplayCameraVtable);
    SetField<uint32_t>(camera, 0x58, authoredBits);
    RunPacketCopy(fovSite, camera, packet);
    const double expected = 2.0 * std::atan(std::tan(authored / 2.0) * 1.35);
    Check(std::fabs(Field<float>(packet, 0x104) - expected) < 1e-6,
          "the gameplay camera's own angle is widened to 135%");
    const uint32_t first = Field<uint32_t>(packet, 0x104);
    SetField<uint32_t>(packet, 0x104, 0);
    RunPacketCopy(fovSite, camera, packet);
    Check(Field<uint32_t>(packet, 0x104) == first, "an unchanged angle uses the cached conversion");
    SetField<uintptr_t>(camera, 0, 0x727268);  // another class, here the main-menu window's vtable
    RunPacketCopy(fovSite, camera, packet);
    Check(Field<uint32_t>(packet, 0x104) == authoredBits, "cameras of other classes keep their angle");
    SetFovPercent(kFovDefault);
    SetField<uintptr_t>(camera, 0, kGameplayCameraVtable);
    RunPacketCopy(fovSite, camera, packet);
    Check(Field<uint32_t>(packet, 0x104) == authoredBits, "100% copies the authored angle exactly");

    uint8_t* aspectSite = CodeOf(&PacketAspectReplica);
    constexpr uint8_t aspectBytes[] = {0x8b, 0x4f, 0x6c, 0x89, 0x8e, 0xf0, 0x00, 0x00, 0x00};
    Check(std::memcmp(aspectSite, aspectBytes, sizeof aspectBytes) == 0,
          "replica matches the game's bytes after the vertical scale");
    g_cameraAspectReturn = reinterpret_cast<uintptr_t>(aspectSite) + sizeof aspectBytes;
    Check(WriteJump(aspectSite, aspectBytes, sizeof aspectBytes,
                    reinterpret_cast<const void*>(&CameraAspectStub)) == nullptr,
          "the proportion patch writes its jump");
    // The first mission's camera-space planes as the game copies them: near, far, left, right, bottom, top.
    const float planes[6][4] = {{0, 0, 1, -1},      {0, 0, -1, 30000},      {-0.8320f, 0, 0.5548f, 0},
                                {0.8320f, 0, 0.5548f, 0}, {0, -0.8816f, 0.4720f, 0}, {0, 0.8816f, 0.4720f, 0}};
    const auto resetPacket = [&] {
        SetField<float>(packet, 0x124, 1.0f);
        std::memcpy(packet + 0x30, planes, sizeof planes);
        SetField<uint32_t>(packet, 0x134, 6);
    };
    // Tangent of a side plane (x/z normal ratio) or a vertical one (y/z).
    const auto tangent = [&](int plane, int axis) {
        return std::fabs(Field<float>(packet, 0x30 + plane * 16 + 8) / Field<float>(packet, 0x30 + plane * 16 + axis * 4));
    };
    SetField<float>(camera, 0x6c, 2.5f);
    resetPacket();
    SetCameraScreen(1920, 1080, 1920, 1080);
    SetFovPercent(kFovDefault);  // refreshes the adjustment flag
    const float xmm0After = RunKeepingXmm0(aspectSite, camera, packet, 7.25f);
    Check(std::fabs(Field<float>(packet, 0x124) - 0.75f) < 1e-6f && Field<float>(packet, 0xf0) == 2.5f,
          "the gameplay camera's vertical scale becomes 0.75 at 16:9 and the original copy still runs");
    // 100% keeps the original view across; at 16:9 the proportions then show 3/4 of the 4:3 lens's height.
    // A plane's |z/n| ratio is the half-angle's tangent, so it scales with the tangent factor.
    Check(std::fabs(tangent(2, 0) - 0.5548 / 0.8320) < 1e-5 && std::fabs(tangent(3, 0) - 0.5548 / 0.8320) < 1e-5 &&
              std::fabs(tangent(5, 1) - 0.4720 / 0.8816 * 0.75) < 1e-5 &&
              Field<float>(packet, 0x30 + 16 + 12) == 30000.0f,
          "16:9 at 100% keeps the side clip planes and the far plane and narrows the vertical ones to 3/4");
    Check(xmm0After == 7.25f, "the packet stub preserves XMM0");
    resetPacket();
    SetFovPercent(140);
    RunPacketCopy(aspectSite, camera, packet);
    Check(std::fabs(tangent(2, 0) - 0.5548 / 0.8320 * 1.4) < 1e-5 &&
              std::fabs(tangent(4, 1) - 0.4720 / 0.8816 * 1.4 * 0.75) < 1e-5,
          "140% at 16:9 widens the side planes by 1.4 and the vertical ones by 1.4 x 3/4");
    resetPacket();
    SetField<uintptr_t>(camera, 0, 0x727268);
    RunPacketCopy(aspectSite, camera, packet);
    Check(Field<float>(packet, 0x124) == 1.0f && std::memcmp(packet + 0x30, planes, sizeof planes) == 0,
          "other cameras keep their vertical scale and planes");
    SetField<uintptr_t>(camera, 0, kGameplayCameraVtable);
    SetCameraScreen(4, 3, 4, 3);
    SetFovPercent(kFovDefault);
    RunPacketCopy(aspectSite, camera, packet);
    Check(Field<float>(packet, 0x124) == 1.0f && std::memcmp(packet + 0x30, planes, sizeof planes) == 0,
          "the stock lens leaves the packet unchanged");

    // Proportions through the builder: half-width tan(angle/2), half-height tan(angle/2)·(H/W)·helper·scale. At 100%
    // the width is the authored one up to 16:9; wider screens keep the height 16:9 shows and add the sides. The helper's
    // inputs w, h are the back buffer in fullscreen, with the width halved or divided by 3 on very wide screens, and the
    // desktop's work area in a window.
    SetField<uint32_t>(camera, 0x58, authoredBits);
    struct Screen { unsigned w, h, W, H, divisor; double width; const char* what; };
    for (const Screen& screen :
         {Screen{1920, 1080, 1920, 1080, 1, 1.0, "16:9 keeps the original view across"},
          Screen{1920, 1200, 1920, 1200, 1, 1.0, "16:10 keeps the original view across"},
          Screen{1280, 1024, 1280, 1024, 1, 1.0, "5:4 keeps the original view across"},
          Screen{3440, 1440, 3440, 1440, 2, 3440.0 / 2560, "21:9 fullscreen keeps the height of view of 16:9"},
          Screen{5760, 1080, 5760, 1080, 3, 3.0, "three monitors keep the height of view of 16:9"},
          Screen{1920, 1057, 1280, 540, 1, 4.0 / 3, "a 21:9 window keeps the height of view of 16:9"}}) {
        SetCameraScreen(screen.w, screen.h, screen.W, screen.H);
        SetFovPercent(kFovDefault);
        RunPacketCopy(fovSite, camera, packet);
        const double halfWidth = std::tan(Field<float>(packet, 0x104) / 2.0);
        const double helper = 0.75 * (screen.w / screen.divisor) / screen.h;
        const double halfHeight = halfWidth * screen.H / screen.W * helper * g_cameraAspectScale;
        Check(std::fabs(halfWidth - std::tan(authored / 2.0) * screen.width) < 1e-5 &&
                  std::fabs(halfWidth / halfHeight - double(screen.W) / screen.H) < 1e-5,
              screen.what);
    }
    SetCameraScreen(1024, 768, 1024, 768);
    SetFovPercent(kFovDefault);
    RunPacketCopy(fovSite, camera, packet);
    Check(Field<uint32_t>(packet, 0x104) == authoredBits, "4:3 at 100% keeps the authored angle");
    SetFovPercent(kFovDefault);
    SetCameraScreen(4, 3, 4, 3);
    SetFovPercent(kFovDefault);

    // Camera frustum wrapper: the vtable slot is swapped only while it holds the builder; the builder runs with its
    // arguments, then the camera's own planes are widened and normalized again, and the packet no longer widens them.
    {
        volatile long slot = static_cast<long>(reinterpret_cast<uintptr_t>(&ReplicaFrustumBuild));
        const auto builder = reinterpret_cast<uintptr_t>(&ReplicaFrustumBuild);
        const auto wrapper = reinterpret_cast<uintptr_t>(&CameraFrustumStub);
        Check(PatchFrustumSlot(&slot, builder + 1, wrapper) != nullptr && !contracts::g_frustumPatched.load() &&
                  static_cast<uintptr_t>(slot) == builder,
              "the frustum slot is not touched when it holds something else");
        g_cameraFrustumBuild = builder;
        Check(PatchFrustumSlot(&slot, builder, wrapper) == nullptr && static_cast<uintptr_t>(slot) == wrapper &&
                  contracts::g_frustumPatched.load(),
              "the frustum slot is swapped to the wrapper");
        uint8_t frustumCamera[0x200]{};
        const auto plane = [&](int i, int field) { return Field<float>(frustumCamera, 0x74 + 0x38 + i * 16 + field * 4); };
        const auto planeTangent = [&](int i, int axis) { return std::fabs(plane(i, 2) / plane(i, axis)); };
        const auto planeLength = [&](int i) {
            return std::sqrt(plane(i, 0) * plane(i, 0) + plane(i, 1) * plane(i, 1) + plane(i, 2) * plane(i, 2));
        };
        SetCameraScreen(1920, 1080, 1920, 1080);
        SetFovPercent(kFovDefault);  // refreshes the adjustment flag
        reinterpret_cast<FrustumBuild>(static_cast<uintptr_t>(slot))(frustumCamera, nullptr, 1, 2, 3, 4, 5, 6);
        Check(g_builderArgs[0] == 1 && g_builderArgs[5] == 6, "the builder receives its six arguments in order");
        Check(std::fabs(planeTangent(2, 0) - 0.5548 / 0.8320) < 1e-4 &&
                  std::fabs(planeTangent(3, 0) - 0.5548 / 0.8320) < 1e-4 &&
                  std::fabs(planeTangent(5, 1) - 0.4720 / 0.8816 * 0.75) < 1e-4,
              "16:9 at 100% keeps the camera's side planes and narrows the vertical ones to 3/4");
        Check(std::fabs(planeLength(2) - 1.0f) < 1e-5f && std::fabs(planeLength(4) - 1.0f) < 1e-5f &&
                  plane(1, 3) == 30000.0f && plane(0, 3) == -1.0f,
              "the camera's planes stay normalized and near and far are unchanged");
        SetFovPercent(140);
        reinterpret_cast<FrustumBuild>(static_cast<uintptr_t>(slot))(frustumCamera, nullptr, 1, 2, 3, 4, 5, 6);
        Check(std::fabs(planeTangent(2, 0) - 0.5548 / 0.8320 * 1.4) < 1e-4 &&
                  std::fabs(planeTangent(4, 1) - 0.4720 / 0.8816 * 1.4 * 0.75) < 1e-4,
              "140% widens the camera's planes once per build: 1.4 horizontally, 1.4 x 3/4 vertically");
        const float stockScale = 0.5f * 0.8320f / 0.5548f;
        Check(Field<float>(frustumCamera, 0x54) == stockScale && Field<float>(frustumCamera, 0x3c) == 1.0f,
              "the frustum wrapper leaves the camera's screen mapping stock (the HUD is placed with it)");
        {  // portal clip corners: widened only for the packet carrying the FOV stub's angle, and only on wider axes
            uint8_t portalPacket[0x140]{};
            const uint32_t savedOutput = g_cameraFovOutput;
            g_cameraFovOutput = 0x3f9c61aa;
            SetField<uint32_t>(portalPacket, 0x104, 0x3f9c61aa);
            float corner[3] = {0.5f, -0.25f, 10.0f};
            WidenPortalPoint(portalPacket, corner);  // 140% at 16:9: kx 1.4, ky 1.05
            Check(std::fabs(corner[0] - 0.7f) < 1e-6f && std::fabs(corner[1] + 0.25f * 1.05f) < 1e-6f &&
                      corner[2] == 10.0f,
                  "a portal corner of the gameplay packet widens by 1.4 and 1.05, z unchanged");
            SetFovPercent(120);  // at 16:9: kx 1.2, ky 0.9
            float wide[3] = {0.5f, -0.25f, 10.0f};
            WidenPortalPoint(portalPacket, wide);
            Check(std::fabs(wide[0] - 0.6f) < 1e-6f && wide[1] == -0.25f,
                  "a portal corner widens only along the axis that shows more than the original");
            SetFovPercent(kFovDefault);  // 100% at 16:9: kx 1, ky 0.75, so nothing widens
            float stock[3] = {0.5f, -0.25f, 10.0f};
            WidenPortalPoint(portalPacket, stock);
            Check(stock[0] == 0.5f && stock[1] == -0.25f, "at 100% the portal corners keep the stock mapping");
            SetFovPercent(140);
            SetField<uint32_t>(portalPacket, 0x104, 0x3f800000);  // another camera's angle
            float other[3] = {0.5f, -0.25f, 10.0f};
            WidenPortalPoint(portalPacket, other);
            Check(other[0] == 0.5f && other[1] == -0.25f, "another camera's packet is not widened");
            g_cameraFovOutput = savedOutput;
        }
        SetCameraScreen(4, 3, 4, 3);
        SetFovPercent(kFovDefault);
        reinterpret_cast<FrustumBuild>(static_cast<uintptr_t>(slot))(frustumCamera, nullptr, 1, 2, 3, 4, 5, 6);
        Check(std::memcmp(frustumCamera + 0x74 + 0x38, kLoggedPlanes, sizeof kLoggedPlanes) == 0 &&
                  Field<float>(frustumCamera, 0x54) == stockScale && Field<float>(frustumCamera, 0x3c) == 1.0f,
              "the stock lens leaves the camera's planes and screen mapping as built");
        // The packet then copies already widened planes: only its vertical scale changes.
        SetCameraScreen(1920, 1080, 1920, 1080);
        SetFovPercent(kFovDefault);
        resetPacket();
        RunPacketCopy(aspectSite, camera, packet);
        Check(std::fabs(Field<float>(packet, 0x124) - 0.75f) < 1e-6f && std::memcmp(packet + 0x30, planes, sizeof planes) == 0,
              "with the camera wrapper the packet keeps the copied planes and still gets its vertical scale");
        contracts::g_frustumPatched.store(false);
        SetCameraScreen(4, 3, 4, 3);
        SetFovPercent(kFovDefault);
    }

    // HUD lens: without the configured proportion correction and the engine patch, the projection is never replaced.
    d3d8::Matrix hud{};
    const d3d8::Matrix gameplay = {{{1.050647f, 0, 0, 0}, {0, 1.867817f, 0, 0}, {0, 0, 1, 1}, {0, 0, -5, 0}}};
    Check(!HudProjection(gameplay, 1280, 720, hud), "the HUD lens is left alone without the proportion correction");

    Resolution resolution;
    Check(ParseResolution("1920x1080", &resolution) && resolution == Resolution{1920, 1080} &&
              ParseResolution(" 2560 X 1080 ", &resolution) && resolution.width == 2560,
          "resolutions parse");
    Check(!ParseResolution("320x200", &resolution) && !ParseResolution("1920", &resolution) &&
              !ParseResolution("axb", &resolution),
          "invalid resolutions are rejected");
    const auto choices = ResolutionChoices({{800, 600}, {320, 240}, {1920, 1080}, {800, 600}}, {1280, 540});
    Check(choices.size() == 3 && choices[0] == Resolution{800, 600} && choices[1] == Resolution{1280, 540},
          "resolution choices are sorted, unique and include the current mode");

    const std::string ini = "DrawDll RenderD3D.dll\r\nResolution 1920x1080\r\nSubtitles 1\r\n";
    std::string value;
    Check(FindIniLine(ini, "resolution", &value) && value == "1920x1080" && !FindIniLine(ini, "Window", nullptr),
          "game INI keys match case-insensitively");
    Check(SetIniLine(ini, "Resolution", "2560x1080") ==
              "DrawDll RenderD3D.dll\r\nResolution 2560x1080\r\nSubtitles 1\r\n",
          "resolution replaces its line and keeps CRLF");
    const std::string windowed = SetIniLine(ini, "Window", "");
    Check(windowed == ini + "Window\r\n" && SetIniLine(windowed, "Window", "", true) == ini,
          "the bare Window flag is added and removed");
    Check(SetIniLine("A 1\nB 2", "B", "3") == "A 1\nB 3" && SetIniLine("A 1\n", "C", "") == "A 1\nC\n",
          "LF files keep LF");

    const auto fence = [](unsigned width, unsigned height, int offset, int opaque = 255) {
        std::string rgba;
        for (unsigned y = 0; y < height; ++y)
            for (unsigned x = 0; x < width; ++x)
                rgba.append(3, '\0').push_back(static_cast<char>(
                    kFenceAlpha[y * kFenceRows / height][x * kFenceColumns / width] * opaque / 255 -
                    (x < width / 8 ? offset : 0)));
        return IsFenceTexture(reinterpret_cast<const uint8_t*>(rgba.data()), width, height);
    };
    Check(fence(256, 128, 0) && fence(64, 32, 0) && fence(8, 4, 0), "the fence is recognized at any resolution");
    Check(fence(256, 128, 10), "texture format rounding is tolerated");
    Check(fence(256, 128, 0, 240) && fence(64, 32, 0, 240),
          "the fence is recognized in the game's 32-bit textures, whose alpha ends at 240");
    Check(!fence(256, 128, 40) && !fence(128, 128, 0) && !fence(4, 2, 0) && !fence(0, 0, 0),
          "other patterns and shapes are not the fence");

    const auto glow = [](unsigned width, unsigned height, unsigned screenWidth, unsigned screenHeight,
                         unsigned expectedWidth, unsigned expectedHeight) {
        const unsigned before[2] = {width, height};
        const bool changed = GlowBufferSize(width, height, screenWidth, screenHeight);
        return width == expectedWidth && height == expectedHeight &&
               changed == (width != before[0] || height != before[1]);
    };
    Check(glow(960, 540, 1920, 1080, 427, 240) && glow(400, 300, 800, 600, 320, 240) &&
              glow(1720, 720, 3440, 1440, 573, 240) && glow(683, 384, 1366, 768, 427, 240),
          "blur buffers get 240 lines in the screen's proportions");
    Check(glow(320, 240, 640, 480, 320, 240) && glow(480, 270, 1920, 1080, 480, 270) &&
              glow(1920, 1080, 1920, 1080, 1920, 1080) && glow(128, 128, 1920, 1080, 128, 128) &&
              glow(0, 0, 0, 0, 0, 0),
          "640x480 and every other buffer keep their size");

    const auto scroll = [](float u, float v, float scale) {
        return IsTextureScroll({{{scale, 0, 0, 0}, {0, 1, 0, 0}, {u, v, 1, 0}, {0, 0, 0, 1}}});
    };
    Check(scroll(0, 0.4f, 1) && scroll(-0.25f, 0, 1), "an offset in the third row is a scrolling texture");
    Check(!scroll(0, 0, 1) && !scroll(0.5f, 0.5f, 0.5f), "the identity and the reflection matrix are not");

    // The start of the vertex shader that draws smoke cards, 0x77ac50 in the game: dp4 oT0.x, c5, v3 and
    // dp4 oT0.y, c6, v3. c5 and c6 hold the first two columns of the texture matrix.
    uint32_t smokeCards[] = {0xfffe0101, 0x9,        0xe0010000, 0xa0e40005, 0x90e40003,
                             0x9,        0xe0020000, 0xa0e40006, 0x90e40003};
    const auto place = [&](int axis, float offset) {
        const float corner[4] = {0.25f, 0.5f, 0, 1};  // Direct3D completes the game's two coordinates with 0 and 1
        const float column[4] = {axis == 0 ? 1.0f : 0.0f, axis == 1 ? 1.0f : 0.0f, offset, 0};
        const uint32_t swizzle = smokeCards[4 + 4 * axis] >> 16;
        float sum = 0;
        for (int i = 0; i < 4; ++i) sum += column[i] * corner[swizzle >> 2 * i & 3];
        return sum;
    };
    Check(place(0, 0.5f) == 0.25f && place(1, 0.25f) == 0.5f, "the game's smoke cards ignore their texture's offset");
    Check(ScrollSmokeCards(smokeCards) && place(0, 0.5f) == 0.75f && place(1, 0.25f) == 0.75f &&
              place(0, 0) == 0.25f && place(1, 0) == 0.5f,
          "the smoke cards move by their texture's offset");
    smokeCards[7] = 0xa0e40007;
    const std::vector<uint32_t> otherShader(std::begin(smokeCards), std::end(smokeCards));
    Check(!ScrollSmokeCards(smokeCards) && std::equal(otherShader.begin(), otherShader.end(), smokeCards),
          "another shader is refused and left alone");

    // The colour table pass with a two-word comment after the version, as the game stores it.
    std::vector<uint32_t> shader = {0xffff0101, 0x0002fffe, 0x1,        0xffff,     0x42,       0xb00f0000, 0x45,
                                    0xb00f0001, 0xb0e40000, 0x46,       0xb00f0002, 0xb0e40000, 0x46,       0xb00f0003,
                                    0xb0e40000, 0x2,        0x800f0000, 0xb0e40001, 0xb0e40003, 0x2,        0x800f0000,
                                    0x80e40000, 0xb0e40002, 0x1,        0x80080000, 0x90e40000, 0xffff};
    Check(IsColourTableShader(shader.data(), shader.size()), "the colour table pass is recognized");
    Check(!IsColourTableShader(shader.data(), shader.size() - 1) && !IsColourTableShader(shader.data(), 0),
          "a truncated shader is not");
    shader[shader.size() - 2] = 0xb0ff0000;  // the other table pass takes its alpha from the texture
    Check(!IsColourTableShader(shader.data(), shader.size()), "another table pass is not");

    // Last entry of the red, green and blue tables, as captured in the missions.
    Check(IsSlaughterhouseGreyMix(0xa92a2a, 0x2aa92a, 0x2a2aa9), "the slaughterhouse's grey mix is recognized");
    Check(IsSlaughterhouseGreyMix(0xffa92a2a, 0xff2aa92a, 0xff2a2aa9), "whatever the unused alpha holds");
    Check(!IsSlaughterhouseGreyMix(0xff0000, 0x00ff00, 0x0000ff), "neutral tables are not");
    Check(!IsSlaughterhouseGreyMix(0x2a2aa9, 0x2aa92a, 0xa92a2a), "tables in another order are not");
    Check(!IsSlaughterhouseGreyMix(0xa85454, 0x54a854, 0x545454), "another mission's mix is not");
    return failures ? 1 : 0;
}
