// Fix "aspect" and the gameplay camera's field of view, both applied inside the engine's camera packet.
//
// The camera packet constructor (0x623a50) copies ZCAMERA's state; the D3D perspective builder (0x5e64c0) and the
// scene culling setup (0x6c04f0) read the packet. Changing the packet keeps every pass consistent: the fixed-function
// transform, skinned meshes built from the engine's own matrix, and culling. Only ZHM2CameraClass, the gameplay
// camera (vtable 0x7207b0, installed by its constructor at 0x4ee770), is changed; menu and other cameras keep theirs.
//
// Field of view: 0x623a81 copies the angle ([camera+0x58] -> [packet+0x104]); its tangent is scaled by FovPercent.
// Aspect (Hor+): the builder's vertical extent is tan(fov/2)·near·0.75·[packet+0x124] at full viewport, a 4:3 lens
// on any screen. With [aspect] Enabled=1, [packet+0x124] is multiplied by s = (4/3)·h/w (w, h: the helper's inputs) after
// 0x623b25 and the angle's tangent by the back buffer's 0.75·W/H, so the height of view stays the 4:3 lens's and the
// sides widen to the screen. The HUD, drawn with the gameplay camera at fixed vertical positions, stays on screen.
// Clip planes: the packet's frustum planes (+0x30, camera space) come from the camera, built for the authored angle,
// and culling uses them. The same 0x623b25 stub divides their x by the horizontal widening and y by the vertical one,
// for the field of view and for Hor+; without it the widened sides were left empty. Earlier attempts failed in the
// game: a D3D-only correction left skinned characters uncorrected while held weapons were corrected, and narrowing
// the vertical (Vert-) pushed the HUD below the screen. No D3D matrix is changed.
#pragma once

#include <cstdint>

#include "../common/d3d8_min.h"

namespace contracts {

constexpr int kFovMin = 70, kFovMax = 140, kFovStep = 5, kFovDefault = 100;
// Gameplay camera's authored horizontal angle on its 4:3 lens: m11=1.499437 in the first mission (EXP-002), 2·atan(1/m11).
// The ZCAMERA default written at 0x436b5c is 70 degrees, but missions author their own camera angle.
constexpr double kBaseFovXDeg = 67.40;
constexpr uint32_t kStockFovBits = 0x3f9c61aa;          // 70 degrees in radians as written at 0x436b5c
constexpr uintptr_t kGameplayCameraVtable = 0x7207b0;  // ZHM2CameraClass

// The panel's label: the horizontal angle actually rendered at `percent`. Based on the last gameplay camera angle the
// engine patch saw (kBaseFovXDeg before any), widened by the proportion correction when it is on.
double FovDegrees(int percent);
// Multiplier for [packet+0x124] given the aspect helper's inputs (0x6cec10: back buffer in fullscreen, full-screen
// work area in a window). The helper returns 0.75·w/h after dividing a triple- or dual-width w by 3 or 2, and the
// builder yields m22/m11 = 1 / (helper · H/W · scale); (4/3)·h/w makes that the back buffer's W/H in every mode.
float AspectScale(unsigned width, unsigned height);

// Live state shared with the settings panel.
int GetFovPercent();
void SetFovPercent(int percent);  // clamped to kFovMin..kFovMax; applies from the next gameplay packet
bool CameraFovAvailable();        // the engine FOV patch is installed
// ZHM2CameraClass packets built since startup (0x623a81 stub; render thread). Advances while a mission's scene is
// drawn, including behind its pause and inventory screens; stays 0 without the engine patch.
uint32_t GameplayCameraPackets();
// Points the gameplay camera's frustum slot (vtable 0x7207b0 + 0x184, builder 0x4378f0) at a wrapper that widens the
// camera's own clip planes after the builder runs. Swapped atomically only if `slot` still holds `original`. Returns
// a diagnostic, or null on success; the packet's planes are then left to the camera.
const char* PatchFrustumSlot(volatile long* slot, uintptr_t original, uintptr_t wrapper);
// Portal clip 0x6c22e0: a corner it unprojected through the packet's stock screen mapping (0x623f20), widened by
// the gameplay view's factors (x by HorizontalZoom, y by VerticalZoom, each only when above 1). Only for the packet
// whose angle [+0x104] is the one the FOV stub produced; the HUD's own calls to 0x623f20 are not redirected.
void WidenPortalPoint(const uint8_t* packet, float* out);
bool AspectCorrectionEnabled();
void SetAspectBackBuffer(unsigned width, unsigned height);  // updates the engine-side scales
// Sets both scales from the aspect helper's inputs (see AspectScale) and the back buffer the picture is drawn to.
void SetCameraScreen(unsigned helperWidth, unsigned helperHeight, unsigned width, unsigned height);
// For a HUD draw (identity world, depth test ALWAYS) under the corrected gameplay lens, whose m22/m11 equals the back
// buffer's W/H: the stock lens, so the HUD keeps its original screen placement. False for any other projection.
bool HudProjection(const d3d8::Matrix& current, unsigned width, unsigned height, d3d8::Matrix& projection);

}  // namespace contracts
