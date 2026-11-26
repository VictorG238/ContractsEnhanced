#include "../../src/common/d3d8_min.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

int wmain(int argc, wchar_t** argv) {
    if (argc != 4) return 1;
    const bool active = std::wstring_view(argv[3]) == L"active";
    const std::filesystem::path directory = std::filesystem::absolute(argv[2]);
    std::filesystem::create_directories(directory);
    const auto dll = directory / L"d3d8.dll";
    std::filesystem::copy_file(argv[1], dll, std::filesystem::copy_options::overwrite_existing);
    const auto log = directory / L"contracts-enhanced.log";
    std::ofstream(log, std::ios::trunc).close();
    std::ofstream(directory / L"contracts-enhanced.ini") <<
        (active ? "[log]\nLevel=2\n[framelimit]\nEnabled=1\nMaxFps=30\n[timer]\nEnabled=1\n"
                  "[menuscale]\nEnabled=1\nScale=2.25\n[aspect]\nEnabled=1\n"
                : "[log]\nLevel=0\n[framelimit]\nEnabled=1x\n[timer]\nEnabled=1x\n");

    HMODULE module = LoadLibraryW(dll.c_str());
    auto create = module ? reinterpret_cast<d3d8::Create>(GetProcAddress(module, "Direct3DCreate8")) : nullptr;
    if (!create) return 1;
    constexpr UINT sdkVersion = 120;
    void* d3d = create(sdkVersion);
    if (!d3d) return 1;

    const HWND window = CreateWindowExW(0, L"STATIC", L"Contracts D3D8 smoke", WS_OVERLAPPEDWINDOW,
                                       0, 0, 320, 240, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!window) return 1;
    d3d8::DisplayMode mode{};
    if (FAILED(d3d8::MethodAt<d3d8::GetAdapterDisplayMode>(d3d, d3d8::kGetAdapterDisplayMode)(d3d, 0, &mode)))
        return 1;
    d3d8::PresentParameters parameters{};
    parameters.BackBufferWidth = 320;
    parameters.BackBufferHeight = 180;
    parameters.BackBufferFormat = mode.Format;
    parameters.BackBufferCount = 1;
    parameters.SwapEffect = 1;  // D3DSWAPEFFECT_DISCARD
    parameters.hDeviceWindow = window;
    parameters.Windowed = TRUE;
    void* device = nullptr;
    const HRESULT result = d3d8::MethodAt<d3d8::CreateDevice>(d3d, d3d8::kCreateDevice)(
        d3d, 0, 1, window, 0x20 /* software vertex processing */, &parameters, &device);
    if (FAILED(result) || !device) {
        std::printf("D3D8 HAL CreateDevice failed: 0x%08lx\n", result);
        return result == static_cast<HRESULT>(0x8876086aL) ? 77 : 1;  // D3DERR_NOTAVAILABLE
    }

    d3d8::Viewport viewport{0, 0, 320, 180, 0.0f, 1.0f};
    d3d8::Matrix projection{};
    projection.m[0][0] = 1.5f;
    projection.m[1][1] = 2.0f;
    projection.m[2][2] = projection.m[3][3] = 1.0f;
    if (FAILED(d3d8::MethodAt<d3d8::SetViewport>(device, d3d8::kSetViewport)(device, &viewport)) ||
        FAILED(d3d8::MethodAt<d3d8::SetTransform>(device, d3d8::kSetTransform)(device, d3d8::kProjection,
                                                                           &projection))) return 1;
    // The 70-degree gameplay lens on a 16:9 back buffer. The aspect fix works inside the engine's camera packet, so
    // the proxy submits the game's matrix unchanged.
    projection.m[0][0] = 1.428148f;
    projection.m[1][1] = 1.904197f;
    projection.m[2][3] = 1.0f;
    projection.m[3][3] = 0.0f;
    projection.m[3][2] = -0.1f;
    if (FAILED(d3d8::MethodAt<d3d8::SetTransform>(device, d3d8::kSetTransform)(device, d3d8::kProjection,
                                                                           &projection))) return 1;
    parameters.BackBufferWidth = 240;
    parameters.BackBufferHeight = 180;
    if (FAILED(d3d8::MethodAt<d3d8::Reset>(device, d3d8::kReset)(device, &parameters))) return 1;

    const auto present = d3d8::MethodAt<d3d8::Present>(device, d3d8::kPresent);
    const ULONGLONG start = GetTickCount64();
    const int count = active ? 31 : 2;
    for (int frame = 0; frame < count; ++frame) {
        if (FAILED(present(device, nullptr, nullptr, nullptr, nullptr))) return 1;
    }
    const ULONGLONG elapsed = GetTickCount64() - start;
    d3d8::MethodAt<d3d8::Release>(device, d3d8::kRelease)(device);
    d3d8::MethodAt<d3d8::Release>(d3d, d3d8::kRelease)(d3d);
    DestroyWindow(window);

    std::ifstream input(log);
    const std::string diagnostics((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    std::printf("%d frames in %llu ms\n", count, elapsed);
    if (!active) return diagnostics.empty() ? 0 : 1;
    return elapsed >= 920 && diagnostics.find("CreateDevice returned: 320x180") != std::string::npos &&
                   diagnostics.find("Projection: viewport=320x180 m11=1.500000 m22=2.000000") != std::string::npos &&
                   diagnostics.find("Projection: viewport=320x180 m11=1.428148 m22=1.904197") != std::string::npos &&
                   diagnostics.find("aspect: proportion correction enabled") != std::string::npos &&
                   diagnostics.find("menuscale: legacy setting ignored; using the native main-menu projection") !=
                       std::string::npos &&
                   diagnostics.find("Reset: 240x180") != std::string::npos &&
                   diagnostics.find("timer: unrecognized Direct3DCreate8 caller") != std::string::npos &&
                   diagnostics.find("framelimit: 30 FPS") != std::string::npos
               ? 0 : 1;
}
