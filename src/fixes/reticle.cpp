// Keeps the cross of the Enforcer rifle's scope in front of the world (VD-11).
//
// The parts of a scope hang from the camera, about five metres ahead of it, and their materials carry the engine's
// "no depth test" flag (0x20000, read at VA 0x5e7c82). The cross of the Enforcer is the one part without it. The view
// through the scope has its near plane ten times farther away than the scope itself, so in the depth buffer the cross
// lies fifty metres ahead and whatever stands closer than that hides it.
#include "fix.h"

namespace contracts {
namespace {

constexpr DWORD kZWriteEnable = 14;

bool HasState(void* device, DWORD state, DWORD expected) {
    DWORD value = 0;
    return SUCCEEDED(d3d8::MethodAt<d3d8::GetRenderState>(device, d3d8::kGetRenderState)(device, state, &value)) &&
           value == expected;
}

void SetDepthTest(void* device, DWORD function) {
    d3d8::MethodAt<d3d8::SetRenderState>(device, d3d8::kSetRenderState)(device, d3d8::kZFunc, function);
}

// Upright and straight ahead of the camera. The engine folds the view into the world matrix, so only what hangs from the
// camera is ever placed exactly like this. The game's models lie on their back, hence the quarter turn.
bool IsAheadOfCamera(const d3d8::Matrix& world) {
    constexpr float kUpright[3][3] = {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}};
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 3; ++column)
            if (world.m[row][column] != kUpright[row][column]) return false;
    return world.m[3][0] == 0 && world.m[3][1] == 0 && world.m[3][2] > 0;
}

bool BeforeIndexedDraw(void* device, UINT, UINT) {
    d3d8::Matrix world{};
    if (!HasState(device, d3d8::kZFunc, d3d8::kCmpLessEqual) || !HasState(device, kZWriteEnable, FALSE) ||
        FAILED(d3d8::MethodAt<d3d8::GetTransform>(device, d3d8::kGetTransform)(device, d3d8::kWorld, &world)) ||
        !IsAheadOfCamera(world)) return false;
    SetDepthTest(device, d3d8::kCmpAlways);
    return true;
}

// The engine caches the state it set.
void AfterIndexedDraw(void* device) { SetDepthTest(device, d3d8::kCmpLessEqual); }

}  // namespace

extern const Fix kReticleFix = {L"reticle", nullptr, nullptr, nullptr, nullptr, nullptr,
                                nullptr,    nullptr, nullptr, BeforeIndexedDraw, AfterIndexedDraw};

}  // namespace contracts
