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
extern "C" void CameraAspectStub();
extern "C" uintptr_t g_cameraFovReturn;
extern "C" uintptr_t g_cameraAspectReturn;
extern "C" volatile float g_cameraAspectScale;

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

    Check(std::fabs(FovDegrees(100) - 70.0) < 1e-9 && std::fabs(FovDegrees(135) - 86.7) < 0.1,
          "field of view reports the horizontal angle");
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

    // Engine patches, end to end on replicas of the packet-constructor sites inside this executable.
    uint8_t camera[0x80]{};
    uint8_t packet[0x130]{};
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
    SetField<float>(camera, 0x6c, 2.5f);
    SetField<float>(packet, 0x124, 1.0f);
    g_cameraAspectScale = AspectScale(1920, 1080);
    const float xmm0After = RunKeepingXmm0(aspectSite, camera, packet, 7.25f);
    Check(std::fabs(Field<float>(packet, 0x124) - 0.75f) < 1e-6f && Field<float>(packet, 0xf0) == 2.5f,
          "the gameplay camera's vertical scale becomes 0.75 at 16:9 and the original copy still runs");
    Check(xmm0After == 7.25f, "the proportion stub preserves XMM0");
    SetField<float>(packet, 0x124, 1.0f);
    SetField<uintptr_t>(camera, 0, 0x727268);
    RunPacketCopy(aspectSite, camera, packet);
    Check(Field<float>(packet, 0x124) == 1.0f, "other cameras keep their vertical scale");
    SetField<uintptr_t>(camera, 0, kGameplayCameraVtable);
    g_cameraAspectScale = 1.0f;
    RunPacketCopy(aspectSite, camera, packet);
    Check(Field<float>(packet, 0x124) == 1.0f, "a scale of 1 leaves the packet unchanged");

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
