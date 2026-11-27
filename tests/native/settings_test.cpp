// Exercises every F10 panel row through the same Change() path as keyboard and mouse input, against temporary copies
// of contracts-enhanced.ini and HitmanContracts.ini. Included as a translation unit to reach the panel's internals.
#include "../../src/fixes/settings.cpp"

#include <cstdio>
#include <string>

namespace contracts {
extern const Fix kFrameLimitFix;
extern const Fix kAspectFix;
}  // namespace contracts

namespace {

int failures = 0;
void NoLog(const char*, ...) {}

void Check(bool condition, const char* description) {
    if (condition) return;
    std::printf("FAIL: %s\n", description);
    ++failures;
}

std::string ReadText(const wchar_t* path) {
    std::string text;
    contracts::ReadWholeFile(path, &text);
    return text;
}

void WriteText(const wchar_t* path, const std::string& text) { contracts::WriteWholeFile(path, text); }

}  // namespace

int main() {
    using namespace contracts;
    wchar_t directory[MAX_PATH]{};
    GetTempPathW(MAX_PATH, directory);
    wcscat_s(directory, L"contracts-settings-test");
    CreateDirectoryW(directory, nullptr);
    wchar_t modIni[MAX_PATH], gameIni[MAX_PATH];
    swprintf_s(modIni, L"%ls\\contracts-enhanced.ini", directory);
    swprintf_s(gameIni, L"%ls\\HitmanContracts.ini", directory);
    const std::string original = "DrawDll RenderD3D.dll\r\nResolution 1920x1080\r\nSubtitles 1\r\n";
    WriteText(modIni, "[settings]\r\nEnabled=1\r\nFovPercent=85\r\n[framelimit]\r\nEnabled=1\r\nMaxFps=60\r\n");
    WriteText(gameIni, original);
    const FixContext context{modIni, NoLog};

    // Startup: the lens reads the saved field of view; the panel reads the game INI.
    Check(kAspectFix.initialize(context) && GetFovPercent() == 85, "saved field of view is restored at startup");
    Check(kFrameLimitFix.initialize(context) && GetFrameLimit() == 60, "saved frame limit is restored at startup");
    wcscpy_s(g_game.path, gameIni);
    g_game.resolutions = ResolutionChoices({{1280, 720}, {2560, 1440}}, {1920, 1080});
    g_game.resolution = 1;
    g_game.windowed = false;

    // Resolution: steps through the list, wraps, and writes the game INI once the original lines are saved.
    Change(context, ScreenResolution, 1);
    Check(ReadText(gameIni).find("Resolution 2560x1440\r\n") != std::string::npos, "resolution right writes the next mode");
    Check(GetPrivateProfileIntW(L"original", L"Saved", 0, modIni) == 1, "original game INI lines are recorded");
    wchar_t saved[32]{};
    GetPrivateProfileStringW(L"original", L"Resolution", L"", saved, ARRAYSIZE(saved), modIni);
    Check(wcscmp(saved, L"1920x1080") == 0, "the recorded original resolution is the configured one");
    Change(context, ScreenResolution, 1);
    Check(ReadText(gameIni).find("Resolution 1280x720\r\n") != std::string::npos, "resolution wraps to the first mode");
    Change(context, ScreenResolution, -1);
    Check(ReadText(gameIni).find("Resolution 2560x1440\r\n") != std::string::npos, "resolution left wraps back");
    Check(wcscmp(g_page.status, L"Saved. Restart the game to apply.") == 0, "resolution reports a restart");

    // Display mode: toggles the bare Window key without touching other lines.
    Change(context, DisplayMode, 1);
    std::string text = ReadText(gameIni);
    Check(g_game.windowed && text.find("\r\nWindow\r\n") != std::string::npos && text.find("Subtitles 1") != std::string::npos,
          "display mode writes the Window flag");
    Change(context, DisplayMode, -1);
    Check(!g_game.windowed && ReadText(gameIni).find("Window") == std::string::npos, "display mode removes the flag");

    // Field of view: without the engine patch (another executable, or this test) the row does nothing.
    Check(!CameraFovAvailable(), "the engine camera patch is not installed outside the game");
    Change(context, FieldOfView, 1);
    Check(GetFovPercent() == 85, "the field of view row is inert without the engine patch");
    // With it, live and saved values change together through ApplyFov, clamped to 70..140.
    ApplyFov(context, 135);
    Check(GetFovPercent() == 135 && GetPrivateProfileIntW(L"settings", L"FovPercent", 0, modIni) == 135,
          "a wider field of view applies and saves");
    ApplyFov(context, 200);
    Check(GetFovPercent() == 140 && GetPrivateProfileIntW(L"settings", L"FovPercent", 0, modIni) == 140,
          "the field of view stops at 140%");
    ApplyFov(context, 10);
    Check(GetFovPercent() == 70 && GetPrivateProfileIntW(L"settings", L"FovPercent", 0, modIni) == 70,
          "the field of view stops at 70%");

    // Frame rate limit: live pacer and INI.
    Change(context, FrameLimit, 1);
    Check(GetFrameLimit() == 75 && GetPrivateProfileIntW(L"framelimit", L"MaxFps", 0, modIni) == 75,
          "frame rate right steps to the next preset and saves");
    Change(context, FrameLimit, -1);
    Change(context, FrameLimit, -1);
    Check(GetFrameLimit() == 30, "frame rate left steps back");

    // Restore defaults: field of view and frame limit only.
    Change(context, Defaults, 1);
    Check(GetFovPercent() == kFovDefault && GetFrameLimit() == 0 &&
              GetPrivateProfileIntW(L"settings", L"FovPercent", 0, modIni) == kFovDefault &&
              GetPrivateProfileIntW(L"framelimit", L"MaxFps", -5, modIni) == 0,
          "restore defaults resets field of view and frame limit");
    Check(ReadText(gameIni).find("Resolution 2560x1440") != std::string::npos,
          "restore defaults keeps the chosen resolution");

    // Exit: pending game INI changes are applied again if the game rewrote its file.
    WriteText(gameIni, original);
    Detach(context);
    Check(ReadText(gameIni).find("Resolution 2560x1440\r\n") != std::string::npos, "exit re-applies the resolution");

    // Close: releases capture.
    g_capture.store(Capture::Open);
    Change(context, ClosePanel, 1);
    Check(g_capture.load() == Capture::Releasing, "close releases the panel");

    // F10 hint: shown on frames that use the main menu's lens (EXP-002 values), not in the logos or a mission.
    const auto lens = [](float m11, float m22, float m33, float m43) {
        d3d8::Matrix m{};
        m.m[0][0] = m11;
        m.m[1][1] = m22;
        m.m[2][2] = m33;
        m.m[2][3] = 1.0f;
        m.m[3][2] = m43;
        return m;
    };
    const d3d8::Matrix menu = lens(2.414214f, 3.007335f, 1.0f, -5.0f);
    const d3d8::Matrix logos = lens(1.428148f, 1.779014f, 1.0f, -5.0f);
    const d3d8::Matrix mission = lens(1.499437f, 2.665666f, 1.0f, -5.0f);
    d3d8::Matrix flat{};  // non-perspective (2D) projection
    flat.m[0][0] = flat.m[1][1] = flat.m[2][2] = flat.m[3][3] = 1.0f;
    Check(IsMainMenuProjection(menu) && !IsMainMenuProjection(logos) && !IsMainMenuProjection(mission),
          "only the main menu's lens is recognized");
    Check(IsMainMenuProjection(lens(2.414214f, 3.218951f, 1.0f, -5.0f)) &&
              IsMainMenuProjection(lens(2.414214f, 5.505291f, 1.0f, -5.0f)),
          "the main menu's lens is recognized in 1920x1080 fullscreen and in the load-list viewport");
    const d3d8::Matrix load = lens(1.0f, 1.0f, 1.052632f, -0.526316f);
    Check(IsSceneLoadProjection(load) && !IsSceneLoadProjection(menu), "the scene-load lens is recognized");
    MenuFrames frames;
    uint32_t packets = 0;  // gameplay camera packets, as GameplayCameraPackets() reports them
    Check(!frames.EndFrame(packets), "no hint before any camera");
    frames.Projection(load);
    frames.Projection(logos);
    Check(!frames.EndFrame(packets), "no hint in the logos");
    frames.Projection(load);
    frames.Projection(menu);
    frames.Projection(flat);
    Check(frames.EndFrame(packets), "hint on a main menu frame");
    Check(frames.EndFrame(packets), "hint stays while the engine skips the unchanged menu lens");
    frames.Projection(logos);
    frames.Projection(menu);
    Check(frames.EndFrame(packets), "hint when the menu lens is one of several in a frame");
    // A mission: load, then gameplay camera packets. Its pause menu, map and inventory reuse the 45-degree lens.
    frames.Projection(load);
    Check(!frames.EndFrame(packets), "no hint on the loading frame");
    frames.Projection(mission);
    packets += 2;
    Check(!frames.EndFrame(packets), "no hint in a mission");
    frames.Projection(menu);
    ++packets;
    Check(!frames.EndFrame(packets), "no hint on the pause menu or inventory over the mission scene");
    frames.Projection(menu);
    Check(!frames.EndFrame(packets), "no hint on the map, which draws no gameplay camera");
    Check(!frames.EndFrame(packets), "no hint while the map's lens stays cached");
    // Back to the main menu: the scene load ends the mission, even with packets from the frame that unloaded it.
    frames.Projection(load);
    ++packets;
    frames.EndFrame(packets);
    frames.Projection(menu);
    Check(frames.EndFrame(packets), "hint again on the main menu after the mission");

    // Hint placement: right margin mirrors the logo's left one, baseline on CONTRACTS, scaled with the height.
    const HintBounds full = HintPlacement(1920, 1080);
    Check(full.left == 1920 - 400 - 45 && full.top == 1080 - 30 - 86 && full.width == 400 && full.height == 30,
          "hint sits 45 px from the right and 86 px from the bottom at 1080 lines");
    Check(full.top + full.height <= 1032, "hint is above the 48 px band of a cropped screenshot");
    const HintBounds square = HintPlacement(1024, 768);
    Check(square.left > 0 && square.top > 0 && square.left + square.width < 1024 && square.top + square.height < 768,
          "hint stays on screen at 4:3");
    const HintBounds tiny = HintPlacement(640, 480);
    Check(tiny.left > 0 && tiny.left + tiny.width < 640 && tiny.top + tiny.height < 480 && tiny.width == 200,
          "hint keeps a legible minimum size and stays on screen at 640x480");

    DeleteFileW(modIni);
    DeleteFileW(gameIni);
    RemoveDirectoryW(directory);
    return failures ? 1 : 0;
}
