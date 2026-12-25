// Keeps the rain out of rooms seen from inside (VD-07).
//
// The game passes the rain together with clip planes: the volume seen through the window, or the whole view outdoors.
// The renderer has two routines for it. The shared one (0x6d1b70), which OpenGL always uses, skips every drop outside
// the planes. The one with a vertex shader (0x5ebdd0), which only D3D has, never reads them, so drops also fall between
// the camera and the walls. With this fix, rain that comes with planes goes to the shared routine.
#include "indoorrain.h"

#include "../common/code_patch.h"
#include "../common/game_build.h"
#include "fix.h"

namespace {

constexpr uintptr_t kCreateReturn = 0x5e3823;
constexpr uintptr_t kChoice = 0x5d88c0;
// mov al, [esi+13B0h]: the renderer may draw weather with a vertex shader.
constexpr uint8_t kChoiceCode[] = {0x8a, 0x86, 0xb0, 0x13, 0x00, 0x00};

}  // namespace

extern "C" uintptr_t g_rainChoiceReturn = kChoice + sizeof kChoiceCode;

// ESI = renderer, EDI = the rain's parameters, whose +10h points to the planes (their count first). The game tests AL
// next: 0 takes the shared routine. ECX and the flags are free here.
extern "C" __declspec(naked) void RainChoiceStub() {
    __asm {
        mov al, [esi+13B0h]
        mov ecx, [edi+10h]
        test ecx, ecx
        jz done
        cmp dword ptr [ecx], 0
        je done
        xor al, al
    done:
        jmp dword ptr [g_rainChoiceReturn]
    }
}

namespace contracts {
namespace {

volatile LONG g_attempted = 0;

// Same gate as the timer: the renderer's first Direct3DCreate8 call, outside the loader lock.
void OnDirect3DCreate(const FixContext& context, uintptr_t caller) {
    if (caller != kCreateReturn || InterlockedCompareExchange(&g_attempted, 1, 0) != 0) return;
    if (!IsSupportedGameExecutable()) {
        context.log("indoorrain: executable base or SHA-256 differs");
        return;
    }
    if (const char* error = ClipRain(reinterpret_cast<uint8_t*>(kChoice)))
        context.log("indoorrain: %s", error);
    else
        context.log("indoorrain: rain stays inside its clip planes (Steam 1.0.0.175)");
}

}  // namespace

const char* ClipRain(uint8_t* choice) {
    return WriteJump(choice, kChoiceCode, sizeof kChoiceCode, &RainChoiceStub);
}

extern const Fix kIndoorRainFix = {L"indoorrain", nullptr, nullptr, OnDirect3DCreate};

}  // namespace contracts
