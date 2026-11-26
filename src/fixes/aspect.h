// Fix "aspect" and the settings panel's field of view.
//
// The D3D renderer's aspect helper makes the stock perspective's vertical extent 0.75 times its horizontal extent
// whatever the display aspect (docs/FIXES.md "Aspect evidence"). At 1920x1080 the first mission submits
// m11=1.428148, m22=1.904197: a 4:3 lens stretched over 16:9.
//
// The engine culls scene geometry with its own camera, independently of the D3D matrix. Widening the submitted
// projection (Hor+, a field of view above 100%) shows areas the engine has already skipped (0.3.0 in-game check).
// This fix therefore only narrows: it keeps the stock horizontal angle and sets the vertical angle to the screen
// aspect, so every visible area stays inside the engine's view.
#pragma once

#include "../common/d3d8_min.h"

namespace contracts {

constexpr int kFovMin = 70, kFovMax = 100, kFovStep = 5, kFovDefault = 100;
constexpr double kBaseFovXDeg = 70.0;  // ZCAMERA default, horizontal

// Centred left-handed perspective on the full back buffer with the stock 4:3 lens ratio (m22/m11 = 4/3).
bool IsStockLens(const d3d8::Matrix& m, const d3d8::Viewport& viewport, unsigned width, unsigned height);

// The stock lens at the default 70-degree gameplay camera angle. The main menu, its 3D logo and other authored
// cameras use other angles with the same 4:3 lens; correcting those crops their framing (0.3.0 in-game check).
bool IsGameplayLens(const d3d8::Matrix& m, const d3d8::Viewport& viewport, unsigned width, unsigned height);

// Corrects the proportions (when `correct` and the back buffer is wider than 4:3) and then applies `fovPercent` of
// the original tangent to a gameplay-lens projection. Returns false and leaves `m` unchanged otherwise.
bool AdjustStockLens(d3d8::Matrix& m, const d3d8::Viewport& viewport, unsigned width, unsigned height, bool correct,
                     int fovPercent);

// Horizontal field of view in degrees for `percent` of the stock tangent.
double FovDegrees(int percent);

// Live state shared with the settings panel.
int GetFovPercent();
void SetFovPercent(int percent);  // clamped to kFovMin..kFovMax
bool AspectCorrectionEnabled();

}  // namespace contracts
