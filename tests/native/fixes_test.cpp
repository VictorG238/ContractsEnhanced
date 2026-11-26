#include "../../src/common/game_ini.h"
#include "../../src/fixes/framelimit.h"
#include "../../src/fixes/fix.h"
#include "../../src/fixes/aspect.h"
#include "../../src/fixes/menuscale.h"

#include <cmath>
#include <cstdio>
#include <string>

namespace {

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
    d3d8::Matrix m = lens;
    Check(!AdjustStockLens(m, full, 1920, 1080, false, kFovDefault), "disabled lens leaves the matrix unchanged");
    Check(AdjustStockLens(m, full, 1920, 1080, true, kFovDefault) && m.m[0][0] == lens.m[0][0] &&
              m.m[1][1] > lens.m[1][1] && std::fabs(m.m[1][1] / m.m[0][0] - 16.0f / 9.0f) < 1e-5f,
          "proportions keep the horizontal angle and only narrow the vertical one");
    m = lens;
    Check(!AdjustStockLens(m, {0, 0, 1024, 768, 0.0f, 1.0f}, 1024, 768, true, kFovDefault),
          "4:3 stays unchanged");
    m = lens;
    Check(AdjustStockLens(m, full, 1920, 1080, false, 80) && std::fabs(m.m[0][0] - lens.m[0][0] * 1.25f) < 1e-5f &&
              std::fabs(m.m[1][1] - lens.m[1][1] * 1.25f) < 1e-5f,
          "a narrower field of view scales both tangents");
    m = lens;
    Check(!AdjustStockLens(m, full, 1920, 1080, false, 125), "the field of view never widens past the engine view");
    m = lens;
    Check(!AdjustStockLens(m, {672, 0, 576, 1080, 0.0f, 1.0f}, 1920, 1080, true, 80),
          "partial viewports such as the keyhole stay native");
    m = lens;
    m.m[1][1] = m.m[0][0] * 1.2457f;  // windowed main-menu ratio
    Check(!AdjustStockLens(m, full, 1920, 1080, true, 80), "other lens ratios stay native");
    m = lens;
    m.m[0][0] = 2.414214f;  // 45-degree main-menu camera with the same 4:3 lens
    m.m[1][1] = 2.414214f * 4.0f / 3.0f;
    Check(IsStockLens(m, full, 1920, 1080) && !AdjustStockLens(m, full, 1920, 1080, true, 80),
          "main-menu and authored cameras keep their framing");
    m = lens;
    m.m[2][3] = 0.0f;
    m.m[3][3] = 1.0f;
    Check(!AdjustStockLens(m, full, 1920, 1080, true, 80), "orthographic projections stay native");
    Check(std::fabs(FovDegrees(100) - 70.0) < 1e-9, "field of view reports the horizontal angle");
    SetFovPercent(500);
    Check(GetFovPercent() == kFovMax, "field of view clamps to the original angle");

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
