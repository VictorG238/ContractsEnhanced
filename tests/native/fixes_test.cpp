#include "../../src/fixes/framelimit.h"
#include "../../src/fixes/fix.h"
#include "../../src/fixes/menuscale.h"

#include <cstdio>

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
    return failures ? 1 : 0;
}
