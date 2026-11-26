// Fix "aspect" and the gameplay camera's field of view, both applied inside the engine's camera packet.
//
// The camera packet constructor (0x623a50) copies ZCAMERA's state; the D3D perspective builder (0x5e64c0) and the
// scene culling setup (0x6c04f0) read the packet. Changing the packet keeps every pass consistent: the fixed-function
// transform, skinned meshes built from the engine's own matrix, and culling. Only ZHM2CameraClass, the gameplay
// camera (vtable 0x7207b0, installed by its constructor at 0x4ee770), is changed; menu and other cameras keep theirs.
//
// Field of view: 0x623a81 copies the angle ([camera+0x58] -> [packet+0x104]); its tangent is scaled by FovPercent.
// Aspect: the builder's vertical extent is tan(fov/2)·near·0.75·[packet+0x124] at full viewport, a 4:3 lens on any
// screen. With [aspect] Enabled=1, [packet+0x124] is multiplied by (4/3)·height/width after 0x623b25, so the
// horizontal angle stays and the vertical proportion matches the screen. A D3D-only correction left skinned
// characters uncorrected while held weapons were corrected (0.3.0 in-game report), so no D3D matrix is changed.
#pragma once

#include <cstdint>

#include "../common/d3d8_min.h"

namespace contracts {

constexpr int kFovMin = 70, kFovMax = 140, kFovStep = 5, kFovDefault = 100;
constexpr double kBaseFovXDeg = 70.0;                  // ZCAMERA default, horizontal
constexpr uint32_t kStockFovBits = 0x3f9c61aa;          // 70 degrees in radians as written at 0x436b5c
constexpr uintptr_t kGameplayCameraVtable = 0x7207b0;  // ZHM2CameraClass

// Percent of the 70-degree horizontal tangent -> horizontal angle (the panel's label).
double FovDegrees(int percent);
// Multiplier for [packet+0x124] given the aspect helper's inputs (0x6cec10: back buffer in fullscreen, full-screen
// work area in a window). The helper returns 0.75·w/h after dividing a triple- or dual-width w by 3 or 2, and the
// builder yields m22/m11 = 1 / (helper · H/W · scale); (4/3)·h/w makes that the back buffer's W/H in every mode.
float AspectScale(unsigned width, unsigned height);

// Live state shared with the settings panel.
int GetFovPercent();
void SetFovPercent(int percent);  // clamped to kFovMin..kFovMax; applies from the next gameplay packet
bool CameraFovAvailable();        // the engine FOV patch is installed
bool AspectCorrectionEnabled();
void SetAspectBackBuffer(unsigned width, unsigned height);  // updates the engine-side scale

}  // namespace contracts
