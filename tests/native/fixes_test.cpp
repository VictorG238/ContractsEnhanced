#include "../../src/common/code_patch.h"
#include "../../src/common/game_ini.h"
#include "../../src/fixes/framelimit.h"
#include "../../src/fixes/fix.h"
#include "../../src/fixes/aspect.h"
#include "../../src/fixes/menuscale.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

extern "C" void CameraFovStub();
extern "C" uintptr_t g_cameraFovReturn;

// The game's packet copy (mov ecx,[edi+58h]; mov [esi+104h],ecx) followed by the instruction the stub returns to.
extern "C" __declspec(naked) void PacketCopyReplica() {
    __asm {
        mov ecx, [edi+58h]
        mov [esi+104h], ecx
        ret
    }
}

namespace {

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

    // Stock first-mission lens at 1920x1080 (EXP-001): m11=1.428148, m22=1.904197.
    const d3d8::Viewport full{0, 0, 1920, 1080, 0.0f, 1.0f};
    d3d8::Matrix lens{};
    lens.m[0][0] = 1.428148f;
    lens.m[1][1] = 1.428148f * 4.0f / 3.0f;
    lens.m[2][2] = 1.0002f;
    lens.m[2][3] = 1.0f;
    lens.m[3][2] = -0.10002f;
    Check(IsStockLens(lens, full, 1920, 1080), "first-mission projection is the stock 4:3 lens");
    const float stock = GameplayM11(kFovDefault);
    Check(std::fabs(stock - 1.428148f) < 1e-5f, "the 70-degree gameplay camera submits m11=1.428148");
    d3d8::Matrix m = lens;
    Check(CorrectGameplayProportions(m, full, 1920, 1080, stock) && m.m[0][0] == lens.m[0][0] &&
              m.m[1][1] > lens.m[1][1] && std::fabs(m.m[1][1] / m.m[0][0] - 16.0f / 9.0f) < 1e-5f,
          "proportions keep the horizontal angle and only narrow the vertical one");
    m = lens;
    Check(!CorrectGameplayProportions(m, {0, 0, 1024, 768, 0.0f, 1.0f}, 1024, 768, stock), "4:3 stays unchanged");
    m = lens;
    Check(!CorrectGameplayProportions(m, {672, 0, 576, 1080, 0.0f, 1.0f}, 1920, 1080, stock),
          "partial viewports such as the keyhole stay native");
    m = lens;
    m.m[1][1] = m.m[0][0] * 1.2457f;  // windowed main-menu ratio
    Check(!CorrectGameplayProportions(m, full, 1920, 1080, stock), "other lens ratios stay native");
    m = lens;
    m.m[0][0] = 2.414214f;  // 45-degree main-menu camera with the same 4:3 lens
    m.m[1][1] = 2.414214f * 4.0f / 3.0f;
    Check(IsStockLens(m, full, 1920, 1080) && !CorrectGameplayProportions(m, full, 1920, 1080, stock),
          "main-menu and authored cameras keep their framing");
    m = lens;
    m.m[2][3] = 0.0f;
    m.m[3][3] = 1.0f;
    Check(!CorrectGameplayProportions(m, full, 1920, 1080, stock), "orthographic projections stay native");
    // A wider engine camera submits a smaller m11 with the same 4:3 lens; the correction follows it.
    m = lens;
    m.m[0][0] = GameplayM11(135);
    m.m[1][1] = m.m[0][0] * 4.0f / 3.0f;
    Check(!CorrectGameplayProportions(m, full, 1920, 1080, stock) &&
              CorrectGameplayProportions(m, full, 1920, 1080, GameplayM11(135)) &&
              std::fabs(m.m[1][1] / lens.m[1][1] - 1.0f) < 0.015f,
          "135% with widescreen proportions keeps about the original vertical view");
    Check(std::fabs(FovDegrees(100) - 70.0) < 1e-9 && std::fabs(FovDegrees(135) - 86.7) < 0.1,
          "field of view reports the horizontal angle");
    SetFovPercent(500);
    Check(GetFovPercent() == kFovMax, "field of view clamps to 140%");
    SetFovPercent(10);
    Check(GetFovPercent() == kFovMin, "field of view clamps to 70%");

    // Engine patch, end to end on a replica of the packet copy at 0x623a81 inside this executable.
    struct Camera { uintptr_t vtable; uint8_t pad[0x54]; uint32_t fov; } camera{};
    static_assert(offsetof(Camera, fov) == 0x58, "ZCAMERA angle offset");
    struct Packet { uint8_t pad[0x104]; uint32_t fov; } packet{};
    auto* site = reinterpret_cast<uint8_t*>(&PacketCopyReplica);
    if (site[0] == 0xe9) {  // incremental-link thunk
        int32_t relative;
        std::memcpy(&relative, site + 1, sizeof relative);
        site += 5 + relative;
    }
    constexpr uint8_t original[] = {0x8b, 0x4f, 0x58, 0x89, 0x8e, 0x04, 0x01, 0x00, 0x00};
    Check(std::memcmp(site, original, sizeof original) == 0, "replica matches the game's packet copy bytes");
    const uint8_t wrong[9] = {};
    Check(WriteJump(site, wrong, sizeof wrong, reinterpret_cast<const void*>(&CameraFovStub)) != nullptr &&
              std::memcmp(site, original, sizeof original) == 0,
          "the patch refuses different original bytes");
    g_cameraFovReturn = reinterpret_cast<uintptr_t>(site) + sizeof original;
    Check(WriteJump(site, original, sizeof original, reinterpret_cast<const void*>(&CameraFovStub)) == nullptr &&
              site[0] == 0xe9 && site[5] == 0x90 && site[8] == 0x90,
          "the patch writes a jump padded with NOPs");
    // First-mission gameplay camera: m11=1.499437, about 67.4 degrees.
    const float authored = static_cast<float>(2.0 * std::atan(1.0 / 1.499437));
    uint32_t authoredBits;
    std::memcpy(&authoredBits, &authored, sizeof authoredBits);
    SetFovPercent(135);
    camera.vtable = kGameplayCameraVtable;
    camera.fov = authoredBits;
    RunPacketCopy(site, &camera, &packet);
    float written;
    std::memcpy(&written, &packet.fov, sizeof written);
    const double expected = 2.0 * std::atan(std::tan(authored / 2.0) * 1.35);
    Check(std::fabs(written - expected) < 1e-6, "the gameplay camera's own angle is widened to 135%");
    Check(std::fabs(GameplayCameraM11() - 1.499437f / 1.35f) < 1e-4f,
          "the proportion correction follows the gameplay camera's converted angle");
    const uint32_t first = packet.fov;
    packet.fov = 0;
    RunPacketCopy(site, &camera, &packet);
    Check(packet.fov == first, "an unchanged angle uses the cached conversion");
    camera.vtable = 0x727268;  // another class, here the main-menu window's vtable
    RunPacketCopy(site, &camera, &packet);
    Check(packet.fov == authoredBits, "cameras of other classes keep their angle");
    SetFovPercent(kFovDefault);
    camera.vtable = kGameplayCameraVtable;
    RunPacketCopy(site, &camera, &packet);
    Check(packet.fov == authoredBits, "100% copies the authored angle exactly");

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
    return failures ? 1 : 0;
}
