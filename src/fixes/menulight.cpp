// Keeps the main menu's lamp in its own warm colour (VD-01a).
//
// The post filter ends with a pass that maps the picture through three colour tables. The main menu's tables turn the
// amber lamp white. Leaving that one pass out of the menu keeps the lamp's colour, as the OpenGL renderer shows it, and
// the blue beam of the lightning, which other passes draw. Missions keep their tables.
#include "menulight.h"

#include <cstring>

#include "../common/game_build.h"
#include "fix.h"

namespace contracts {

bool IsColourTableShader(const uint32_t* tokens, size_t count) {
    // ps_1_1: tex t0 / texreg2ar t1, t0 / texreg2gb t2, t0 / texreg2gb t3, t0 / add r0, t1, t3 / add r0, r0, t2 /
    // mov r0.a, v0
    constexpr uint32_t kCode[] = {0xffff0101, 0x42,       0xb00f0000, 0x45,       0xb00f0001, 0xb0e40000,
                                  0x46,       0xb00f0002, 0xb0e40000, 0x46,       0xb00f0003, 0xb0e40000,
                                  0x2,        0x800f0000, 0xb0e40001, 0xb0e40003, 0x2,        0x800f0000,
                                  0x80e40000, 0xb0e40002, 0x1,        0x80080000, 0x90e40000, 0xffff};
    size_t matched = 0;
    for (size_t i = 0; i < count; ++i) {
        if ((tokens[i] & 0xffff) == 0xfffe) {  // a comment, with its length in the high word
            i += tokens[i] >> 16 & 0x7fff;
            continue;
        }
        if (tokens[i] != kCode[matched]) return false;
        if (++matched == sizeof kCode / sizeof *kCode) return true;
    }
    return false;
}

bool IsColourTablePass(void* device) {
    DWORD shader = 0;
    uint32_t code[256];
    DWORD size = sizeof code;
    return SUCCEEDED(d3d8::MethodAt<d3d8::GetShader>(device, d3d8::kGetPixelShader)(device, &shader)) && shader &&
           SUCCEEDED(d3d8::MethodAt<d3d8::GetShaderFunction>(device, d3d8::kGetPixelShaderFunction)(
               device, shader, code, &size)) &&
           IsColourTableShader(code, size / sizeof *code);
}

namespace {

// The game's own test at 0x56e09e: globals->GetBool("InsideMainMenu", &value).
constexpr uintptr_t kSystemPointer = 0x79457c, kMenuKey = 0x76b298, kMenuTest = 0x56e09e;
constexpr uint8_t kMenuTestCode[] = {0x8b, 0x10, 0x68, 0x98, 0xb2, 0x76, 0x00, 0x8b,
                                     0xc8, 0xff, 0x92, 0x90, 0x00, 0x00, 0x00};
constexpr size_t kSceneOffset = 0xa5, kGlobalsOffset = 0x2c59;
constexpr int kGetBool = 0x90 / 4;

void (*g_log)(const char*, ...) = nullptr;
bool g_skipping = false;

bool Initialize(const FixContext& context) {
    g_log = context.log;
    if (IsSupportedGameExecutable() &&
        std::memcmp(reinterpret_cast<const void*>(kMenuTest), kMenuTestCode, sizeof kMenuTestCode) == 0) return true;
    g_log("menulight: unsupported executable");
    return false;
}

bool InsideMainMenu() {
    uint8_t* system = nullptr;
    uint8_t* scene = nullptr;
    std::memcpy(&system, reinterpret_cast<const void*>(kSystemPointer), sizeof system);
    if (system) std::memcpy(&scene, system + kSceneOffset, sizeof scene);
    if (!scene) return false;
    using GetBool = void(__thiscall*)(void*, const char*, bool*);
    void* globals = scene + kGlobalsOffset;
    bool value = false;
    (*static_cast<GetBool**>(globals))[kGetBool](globals, reinterpret_cast<const char*>(kMenuKey), &value);
    return value;
}

bool SkipPrimitive(void* device) {
    if (!IsColourTablePass(device)) return false;
    const bool skip = InsideMainMenu();
    if (skip != g_skipping) g_log("menulight: colour tables %s", skip ? "off in the main menu" : "on");
    g_skipping = skip;
    return skip;
}

constexpr Fix MakeFix() {
    Fix fix{L"menulight", Initialize, nullptr};
    fix.onSkipPrimitive = SkipPrimitive;
    return fix;
}

}  // namespace

extern const Fix kMenuLightFix = MakeFix();

}  // namespace contracts
