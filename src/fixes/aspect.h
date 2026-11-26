// Fix "aspect" and the gameplay camera's field of view.
//
// Field of view: the camera packet constructor copies ZCAMERA's angle at 0x623a81 ([camera+0x58] ->
// [packet+0x104]). Both the D3D perspective builder (0x5e64c0) and the scene culling setup (0x6c04f0) read the packet,
// so changing the copy widens or narrows the drawn view and the culled view together. Only ZHM2CameraClass, the
// gameplay camera (vtable 0x7207b0, installed by its constructor at 0x4ee770), is changed: its authored angle (67.4
// degrees in the first mission) is scaled by the panel's tangent percentage. Menu and other cameras keep their angle.
// A projection-only change showed culled scenery in the game, so the field of view is never applied to the D3D matrix.
//
// Aspect: the D3D renderer's aspect helper makes the stock perspective's vertical extent 0.75 times its horizontal
// extent whatever the display aspect (docs/FIXES.md "Aspect evidence"). With [aspect] Enabled=1 the gameplay
// camera's projection keeps its horizontal angle and gets the screen's vertical proportion, which only narrows the
// view.
#pragma once

#include <cstdint>

#include "../common/d3d8_min.h"

namespace contracts {

constexpr int kFovMin = 70, kFovMax = 140, kFovStep = 5, kFovDefault = 100;
constexpr double kBaseFovXDeg = 70.0;          // ZCAMERA default, horizontal
constexpr uint32_t kStockFovBits = 0x3f9c61aa;          // 70 degrees in radians as written at 0x436b5c
constexpr uintptr_t kGameplayCameraVtable = 0x7207b0;  // ZHM2CameraClass

// Percent of the 70-degree horizontal tangent -> horizontal angle (the panel's label).
double FovDegrees(int percent);
// m11 the renderer submits for a 70-degree camera at `percent`.
float GameplayM11(int percent);
// m11 of the gameplay camera's last converted angle, or 0 before the first gameplay packet.
float GameplayCameraM11();

// Centred left-handed perspective on the full back buffer with the stock 4:3 lens ratio (m22/m11 = 4/3).
bool IsStockLens(const d3d8::Matrix& m, const d3d8::Viewport& viewport, unsigned width, unsigned height);

// Sets m22 = m11 × width / height for the gameplay camera's stock lens (m11 equal to `gameplayM11`) on a back
// buffer wider than 4:3. Returns false and leaves `m` unchanged otherwise.
bool CorrectGameplayProportions(d3d8::Matrix& m, const d3d8::Viewport& viewport, unsigned width, unsigned height,
                                float gameplayM11);

// Live state shared with the settings panel.
int GetFovPercent();
void SetFovPercent(int percent);  // clamped to kFovMin..kFovMax; applies from the next gameplay packet
bool CameraFovAvailable();        // the engine patch is installed
bool AspectCorrectionEnabled();

}  // namespace contracts
