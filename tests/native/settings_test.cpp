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

    // Field of view: live value and saved value change together, clamped to 70..100.
    Change(context, FieldOfView, 1);
    Check(GetFovPercent() == 90 && GetPrivateProfileIntW(L"settings", L"FovPercent", 0, modIni) == 90,
          "field of view right widens toward the original and saves");
    for (int i = 0; i < 4; ++i) Change(context, FieldOfView, 1);
    Check(GetFovPercent() == 100, "field of view stops at the original angle");
    for (int i = 0; i < 10; ++i) Change(context, FieldOfView, -1);
    Check(GetFovPercent() == 70 && GetPrivateProfileIntW(L"settings", L"FovPercent", 0, modIni) == 70,
          "field of view stops at 70%");
    d3d8::Matrix lens{};
    lens.m[0][0] = 1.428148f;
    lens.m[1][1] = 1.904197f;
    lens.m[2][3] = 1.0f;
    const d3d8::Viewport full{0, 0, 1920, 1080, 0.0f, 1.0f};
    Check(AdjustStockLens(lens, full, 1920, 1080, false, GetFovPercent()) && lens.m[0][0] > 2.0f,
          "the panel's field of view reaches the projection callback");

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

    DeleteFileW(modIni);
    DeleteFileW(gameIni);
    RemoveDirectoryW(directory);
    return failures ? 1 : 0;
}
