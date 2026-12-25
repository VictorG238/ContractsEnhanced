# Research log

## 2026-11-25 · Executable and reference survey

- `CONFIRMED` Reference workspace clean at `d475810`. Reviewed the registry, source module responsibilities, versioning, tests, release payload, agent instructions and experiment history. Preserved the reusable architecture and tool contracts, and recorded the Contracts applicability of each reference fix. [Fix catalog](FIXES.md)
- `CONFIRMED` Local Steam build `172034` contains `HitmanContracts.exe` 1.0.0.175. PE imports and exports, window and timing disassembly, and live D3D8 methods established separate native paths for rendering and simulation. [Executable analysis](EXECUTABLE_ANALYSIS.md) · [Function registry](FUNCTION_REGISTRY.md)

## EXP-001 · Native presentation and clock baseline

`CONFIRMED` in an isolated local copy of the exact Steam executable identified above, with Steam running and the install's OpenGL ReShade wrapper excluded. The game started from its unmodified local executable. `DefaultScene=C00-1\C00-1_MAIN.gms` reproduced the first mission. The original resolution mode was restored in the copy after each comparison batch. The proxy used `[log] Level=2`. The value watcher sampled the clock and delta every 50 ms, comparing stable segments after loading. Raw game files and logs remain under ignored `samples/local/`.

| Case | Observation |
|---|---|
| Original startup scene, 1920×1080, cap off | Main menu settled around 30 FPS. Sampled clock approximately 0.99 game seconds per wall second. |
| Mission, 1920×1080 fullscreen, cap off | `CreateDevice` accepted 1920×1080. Stable samples between 974 and 1,148 Presents/sec. Mean clock rates 0.51 and 0.24 in post-load windows. |
| Mission, 1920×1080 fullscreen, 15 FPS | Stable Presents at 15.00 FPS. Post-load clock rates approximately 0.99–1.01. |
| Mission, 800×600 fullscreen, 60 FPS | `CreateDevice` accepted 800×600. Stable Presents at 60.00 FPS. The full-size perspective matrix matched the 1080p case. |
| Mission, 1920×1080 fullscreen, 144 FPS | Stable Presents at 144.00 FPS. Clock advanced by 0.9798 and 0.9836 game seconds per wall second in post-load samples. |
| Mission, 800×600 fullscreen, monitor cap | The cap selected the monitor's 144 Hz and held 144.00 FPS. |
| Mission, 2560×1080 fullscreen | Native request kept 2560×1080. System D3D8 returned `0x8876086c` before presenting. |
| Mission, 1920×810 windowed | `CreateDevice` returned 1920×810. The measurement window did not reach active gameplay. |

Reproduce with the [binary identity](EXECUTABLE_ANALYSIS.md#binary-identity), the [setup instructions](INSTALL.md), and the [clock watcher commands](FIXES.md#clock-evidence). Compare requested and returned dimensions, projection ratios at matched viewport dimensions, and successful `Present` cadence. Preserve load transitions in local raw data and exclude them from stable clock statistics.

## EXP-002 · Camera and interface tracing

`CONFIRMED` static and runtime. A perspective path retains a 4:3 lens ratio at 16:9. The camera packet, aspect helper and scene and menu geometry paths each have their own evidence. The first investigation narrowed the candidates to engine camera inputs and native UI coordinates. [Camera aspect experiment](experiments/EXP-002_camera_aspect/README.md)

## EXP-003 · Fractional clock accumulation

Run the same 21-second mission sample as EXP-001 with `[timer] Enabled=1` and compare the complete post-load five-second windows. The patch applies from the verified Direct3D 8 startup call. It checks the executable file hash, mapped image, surrounding instructions and original conversion before replacing the four-byte call operand. It suspends and inspects the threads from a startup snapshot during the write. The test harness executes the same clock sequence and verifies the published delta, register and floating-point behavior, and recovery of fractional ticks. [Function registry](FUNCTION_REGISTRY.md)

| Mode | Present rate in post-load samples | Game seconds per wall second with the fix |
|---|---:|---:|
| 800×600 fullscreen, 60 FPS | 60.00 FPS | 0.9995–1.0012 |
| 1920×1080 fullscreen, 144 FPS | Approximately 142–144 FPS, then 144.00 | 0.9998–1.0007 |
| 1920×1080 fullscreen, cap disabled (`MaxFps=-1`) | Approximately 796–1199 FPS | 0.9995–1.0006 |

`CONFIRMED` visually and in diagnostics. An isolated 1280×540 window showed the opening perspective transition and the playable camera with both fixes active, holding about 60 FPS. Keyboard and pause verification remains `OPEN`. The measurements cover the main clock, with movement, animation, input and physical simulation needing independent tests.

## Installer verification

`CONFIRMED` with Inno Setup 6.7.3 and the hash-matched Steam executable in isolated fixtures. A fresh install wrote the Release proxy and selected the 60 FPS cap. Reinstall applied the selected fixes while preserving a custom FPS value and extra INI entries. Setup rejected an unsupported executable and an existing foreign proxy. Uninstall refused a foreign replacement, then removed the Contracts Enhanced proxy when restored and kept the game executable and INI intact. [Installation guide](INSTALL.md)

## F10 input and native menu scaling

`CONFIRMED` during an isolated mission startup at 1280×720 windowed, the F10 build installed the DirectInput and window message handlers successfully. The message handler retains short F10 presses between frames. Interactive confirmation of the revised overlay and the final menu-scale classifier remains `OPEN`. The main-menu experiment is disabled by default. [Fix catalog](FIXES.md)

`CONFIRMED` in 0.2.1 on the hash-matched Steam executable at 1280×720 windowed. With the old INI still requesting `Enabled=1` and `Scale=2.25`, the proxy ignored the legacy option and submitted the stock menu projection (`m11=2.414214`, `m22=3.007335`). The logo, options and seated character used the original framing. Opening and closing F10 also confirmed the new blue-gray palette in the game. [Camera experiment](experiments/EXP-002_camera_aspect/README.md)

## 2026-11-25 · Reference parity for 0.3.0

`CONFIRMED` in the native tests and the proxy smoke test through the system D3D8 runtime. The F10 panel gained the reference's resolution, display mode and field-of-view rows. The `aspect` callback replaced a 320×180 stock lens (`m11=1.5`, `m22=2.0`) with `m22=2.666667` and left the orthographic sample unchanged.

`CONFIRMED` in the tester's 1920×1080 mission screenshot with the development `horplus` build (widening, `m11 = m22 × height / width`): most scenery was missing and the background showed through. The perspective builder at `0x5e64c0` only derives the D3D matrix from the camera packet. `INFERRED`: scene culling uses the engine camera, so the D3D layer can only narrow the view. The fix became the narrowing `aspect` correction, and the field of view is limited to 100%. The same screenshots showed the F10 panel blurred by texture upscaling and a mis-encoded degree sign. The panel is now painted at screen pixels, and the build compiles sources as UTF-8. The proxy now resolves the `Direct3DCreate8` caller through compatibility shims and logs first-chance exceptions. Mission checks of the lens, the INI rows and shimmed launches remain `OPEN`. [Fix catalog](FIXES.md)

Not ported: the reference's `keyhole` and `axebreak` fixes, which target Silent Assassin behavior and missions. Contracts already implements native keyhole mouse steering and a full-height mode-3 viewport. The reference's `resolution` patch is unnecessary on this build. `hdfonts` and UI-only menu scaling remain `OPEN` research.

`CONFIRMED` in the tester's next 1920×1080 screenshots: correcting every stock lens cut off the main menu's 3D HITMAN logo. The saved fullscreen logs show the main menu's cameras using the same 4:3 lens at other angles, and the gameplay camera alone at 70 degrees (`m11=1.428148`). The `aspect` fix and the field of view now target only that camera. The tester also asked for the F10 panel to follow the Contracts menus rather than Silent Assassin's red and black, and reported cramped text. The panel now uses slate-blue surfaces, silver rules and small-caps labels. An offline render of the panel bitmap was checked before installing.

## EXP-004 · Frame rate and clock matrix for 0.3.0

`CONFIRMED` on the hash-matched executable in the isolated copy, first mission (`C00-1\C00-1_MAIN.gms`), proxy at log level 2, 30-second clock samples at 50 ms after an 18-second load. Rates are game seconds per wall second from `[g_pSysInterface+0x28]`, five-second windows. Raw samples are `samples/local/clock-030-*.txt` with logs `run-030-*.log`.

| Mode | Present rate | `timer` off | `timer` on | Predicted off `fps × trunc(1024 / fps) / 1024` |
|---|---:|---:|---:|---:|
| 1280×720 window, cap 60 | 60.00 | 0.979–0.990 | 0.999–1.0005 | 0.996 |
| 1280×720 window, cap 144 | 143.6–144.1 | 0.977–0.982 | 0.999–1.0005 | 0.984 |
| 1920×1080 fullscreen, cap 240 | 240.00 | 0.937–0.938 | 0.9996–1.0008 | 0.9375 |
| 1920×1080 fullscreen, cap 360 | 360.01 | 0.703–0.704 | — | 0.703 |
| 1920×1080 fullscreen, uncapped | 990–1490 | 0.0096–0.545 | 0.9998–1.0002 | 0 above 1024 |

- The frame limiter held every fixed cap to two decimals. In a window, presentation never exceeded the 144 Hz monitor, so caps of 240 and unlimited behaved as 144. Fullscreen reached about 1500 FPS uncapped.
- The unfixed clock follows the truncation model at fixed caps. Above 1024 FPS it nearly stops, the same failure the reference saw in Hitman 2. With `timer` the clock stayed within ±0.1% from 60 to about 1500 FPS.
- `CONFIRMED` runtime: `[sys+0x38]` and `[sys+0x14]` track the main clock within one tick uncapped with `timer` on, so they derive from it. A static survey found 26 sites reading a `+0x2c` float, multiplying by 1024 and calling `_ftol`. Those sampled convert durations or absolute times compared against `[sys+0x38]`, losing under 1 ms once rather than per frame. `OPEN`: animation, physics, NPC and cutscene behavior at high frame rates, which need visual checks.
- One 144 FPS run without `timer` stayed paused (clock constant) and was repeated; the game pauses without focus.

## 2026-11-25 · Engine-camera field of view

`CONFIRMED` in the tester's log: all FOV steps happened in the main menu, where the D3D-only setting had no target, and the setting could not exceed 100%. Static tracing showed the camera packet copy at `0x623a81` feeding both the D3D perspective builder and a scene setup at `0x6c04f0`. REA/Ghidra identified the gameplay camera class `ZHM2CameraClass` (vtable `0x7207b0`). The isolated first mission at 135% submitted `m11=1.110694` from the engine with complete scenery, and the main menu stayed at `m11=2.414214`. The capture also showed a HUD meter moving toward the centre at 135%. [Fix catalog](FIXES.md#camera-field-of-view)

## 2026-11-25 · Engine-side proportions

`CONFIRMED` in the tester's screenshot: with the D3D-only `aspect`, the held briefcase and pistol hung below 47's hands at 4/3 of the hands' distance from the screen centre. The skinned body used the engine's matrix while rigid weapons used the corrected fixed-function transform. REA decompilation of the builder `0x5e64c0` and the helper `0x6cec10` gave the vertical extent in terms of `[packet+0x124]`, and `aspect` now scales that field for `ZHM2CameraClass` after `0x623b25`. The isolated first mission in a window then submitted `m11=1.499437 m22=2.665666` from the engine, with the pistol in 47's hand and the main menu unchanged. [Fix catalog](FIXES.md#aspect)

`CONFIRMED` in the tester's next session: the engine-side Vert- correction hid the whole HUD (health meter, action menu, item box) and the HUD returned with `aspect` off. The HUD is drawn with the gameplay camera near the bottom edge, so a narrower vertical view pushes it off screen. A vertical-scale getter hook did not reach the gameplay packet (flag `0x800000` path). `aspect` now keeps the stock vertical and widens the horizontal tangent (Hor+); the isolated first mission submitted `m11=1.050647 m22=1.867817` with the full HUD visible, moved toward the centre. [Fix catalog](FIXES.md#aspect)

## 2026-11-26 · Clip planes for the widened camera

`CONFIRMED` in the tester's screenshot (rain mission, 1920×1080): with Hor+ the scenery beyond the 4:3 edges was missing and the HUD sat at the 4:3 edges. REA showed that the packet's clip planes are copied from the camera's frustum at `0x623ac8` before they become world planes, so the widened angle never reached culling. A one-time runtime dump gave camera-space planes with side tangent 0.667. The `0x623b25` stub now divides the planes' x and y by the horizontal and vertical widening, for both `aspect` and the field of view. The isolated first mission drew walls to both screen edges. The HUD placement is scene data, so a one-frame draw dump looked at how it reaches D3D: the HUD meter is the draw with an identity world matrix and depth test ALWAYS under the gameplay lens, while every scene draw carries a camera-space world matrix. The proxy now gives those draws the stock lens when the corrected gameplay lens is active, and the isolated mission showed the meter at x≈15 instead of 205 with the action menu at the left edge. [Fix catalog](FIXES.md#aspect)

## 2026-11-26 · F10 hint on the main menu

The tester expected the reference's on-screen F10 hint and found nothing on the Contracts main menu: the 0.3.0 panel only opened on F10, with nothing on screen to point to it. The hint is now drawn from the settings fix. Contracts has no ZWINDOWS menu probe, so the main menu is recognized by its `CONFIRMED` lens from EXP-002 (`m11=2.414214`, `m33=1`, `m43=-5`, unchanged at 135% field of view and after a mission). `CONFIRMED` in the tester's 1920×1080 fullscreen run: a first version that also matched `m22=3.007335` (the 1280×720 window value) never showed the hint, and the log had no hint line. Local fullscreen logs give `m22=3.218951` for the same lens, so `m22` is no longer compared. `CONFIRMED` in the tester's next screenshots: the hint then appeared on the main menu, and also on the in-mission pause menu, map and weapon inventory, which reuse the 45-degree lens. The tester also found the boxed label "pasted on" next to the reference's. A mission is now detected by the `aspect` stub's `ZHM2CameraClass` packet counter, until the next scene-load lens. The hint is lettered like the menu: small capitals, no box, shadowed. The menu face, Bank Gothic Light, is not installed and not embedded, so Century Gothic stands in. Because the projection setter at `0x5e6780` skips unchanged matrices, a frame with no perspective projection keeps the last verdict. The native settings test covers the signature, the per-frame verdict and the placement at 16:9 and 4:3. `OPEN`: in-game confirmation, submenus and the pause menu. [Fix catalog](FIXES.md#settings)

## 2026-11-26 · Camera frustum widened at the source

`CONFIRMED` in the tester's rain-mission screenshots at 1920×1080 with Hor+: scenery was still missing near the screen edges (sky past x≈1720 on the right). That matches the stock 4:3 side tangent cutting at x = 1680, so some pass still culled with the unwidened frustum. Bounded LLVM disassembly and REA (`ev_386819b8…` render path `0x6c0110`; `ev_7a6293ac…` vtable slot) identified the source. The render path calls the camera's frustum builder `0x4378f0` through vtable `+0x184` before building the packet. The builder rebuilds six normalized camera-space planes in the container at `[camera+0x74]` from the authored angle, and the packet copies them via `0x623960`. Widening only the packet left any pass that reads the camera's own planes on the stock frustum. The ZHM2CameraClass vtable slot `0x720934` now points to a wrapper that runs the builder unchanged and then widens and renormalizes the camera's planes; the packet copies them as they are. The F10 label now shows the rendered horizontal angle (67.40° authored in the first mission) instead of assuming 70°. [Fix catalog](FIXES.md#aspect) · [Function registry](FUNCTION_REGISTRY.md)

`CONFIRMED` in the next session: the camera wrapper was active, yet the building beyond the fence at the left edge was still missing while the fence posts there were drawn, so the cause was not edge culling. The culling setup `0x6c04f0` divides the packet angle's half-tangent by the tangent of a constant 0.588176 rad (`0x73d920`, half of 67.40°) to scale distances for the detail buckets. A widened angle made distant objects count as farther away. That double is now widened with the camera, keeping the stock ratio. The tester also judged the Hor+ view at 100% (83.3°) too wide and the 67° horizontal view (then 75%) "normal". 100% now keeps the authored horizontal angle, with the vertical extent following the screen's proportions. `OPEN`: in-game confirmation of both.

## 2026-11-27 · Camera screen mapping for portals

`CONFIRMED` in the owner's screenshot at a high field of view, with the camera planes and the level-of-detail angle already widened (log lines present): the building beyond the fence in the rain mission was still missing in a vertical band at the left edge. LLVM listings showed that the frustum builder `0x4378f0` also writes the camera's normalized screen mapping (`[+0x54] = 0.5/tan(angle/2)`, `[+0x3c] = 1/aspect`). The camera's world-to-screen methods use it, and the packet's copy of it feeds only the orthographic D3D branch. `INFERRED`: the room-gate (portal) test clipped openings to the stock window. Widening the camera's mapping fixed the building (`CONFIRMED`) but broke the HUD, which places its panels with the same mapping, though not its text. Restoring the mapping before Present or after the visible-set pass did not help, and drawing the HUD with the gameplay lens lost the text. A probe on the camera's virtual mapping methods saw no calls in 8640 frames, so the engine reads the packet's copy. The packet's screen-to-camera method `0x623f20` has separate call sites for the HUD (`0x588xxx`) and for the portal clip `0x6c22e0`, which unprojects an opening's screen rectangle into its planes. Only the portal clip's two calls are redirected now, and they widen the result. The camera, its mapping and the HUD are stock again. `CONFIRMED` in the game (owner, 140%): the building and the whole HUD, text included, are right. [Fix catalog](FIXES.md#aspect) · [Function registry](FUNCTION_REGISTRY.md)

## EXP-005 · Main-menu post filter (VD-01)

Question: why the main menu's window rain and lighting differ between the D3D and OpenGL renderers ([VD-01a and VD-01b](VISUAL_DEFECTS.md)).

Setup: isolated copy `samples/local/game` of the hash-matched Steam executable (`189f8ce2…`), ReShade's `opengl32.dll` excluded, Steam running, `DefaultScene=MainMenu.gms`, 1280×720 window, `DisableDXT 1`, `PostFilterLOD 2` and the other video settings of the owner's `HitmanContracts.ini`. Proxy 0.4.0 plus the capture diagnostic, `framelimit` 60 FPS, `timer` on, `aspect` and `settings` off. Renderers switched with `DrawDll`. Screenshots taken with `PrintWindow` of the game window only, in bursts of 50–60 frames 300–400 ms apart to catch the periodic lightning.

- `CONFIRMED` device: hardware vertex processing (`flags=0x40`, not pure), A8R8G8B8 back buffer, automatic D24S8 depth-stencil. The renderer refuses nothing it needs: the failed `CheckDeviceFormat` queries are P8, A8P8, R8G8B8, R3G3B2, A8R3G3B2 and X4R4G4B4, and no `CreateTexture` failed.
- `CONFIRMED` frame structure (329 draws, capture at present 1500): an occlusion pass into a white-cleared 1280×720 target draws the scene black with texture alpha (draws 1–52); a mirrored camera draws the floor reflection into the scene target (53–127); the scene follows (128–216); a mask of one object is drawn into a black target (217–218); a 640×360 chain of four-tap `MULTIPLYADD` blurs (`TEXTUREFACTOR` 0x3f3f3f3f and 0x40404040) and pixel shaders 1–6 combines into the scene target; rain sprites (311), the menu (312–328) and a final copy to the back buffer (329) close the frame.
- `CONFIRMED` the window glass is drawn twice (a 268-primitive strip at camera-space (−31, 59, 463), draws 194–195 and 120–121 in the reflection) with identical states: the droplet texture (256×128 A1R5G5B5, alpha 255 everywhere) `MODULATE2X` the vertex colour, `SRCALPHA/INVSRCALPHA`, no texture transform.
- `CONFIRMED` in screenshots at `PostFilterLOD 2`: outside a flash the glass is dark in both renderers. During a flash D3D saturates the window and the room with a blue beam (window-region brightness 119–130 out of 255) and shows the droplets only inside the beam; OpenGL lights the whole glass evenly with the droplets visible (at most 42) and draws no beam. D3D's ambient tint is cold blue-grey, OpenGL's is warm.
- `CONFIRMED` at `PostFilterLOD 0` in D3D: window-region brightness 9 outside a flash (OpenGL 9–10) and at most 45 in a flash, a warm tint (mean RGB 22, 18, 15), droplets across the whole glass during the flash and no beam, matching OpenGL. One difference remains: D3D's flash also lights 47 and the floor.
- `INFERRED`: VD-01a and VD-01b are the D3D post filter (beam, glow and colour grade), not a missing glass effect. The OpenGL renderer draws no post filter at any `PostFilterLOD`, which also explains why OpenGL loses the tube glow in VD-03b. "Fixed in OpenGL" therefore means "without the post filter" for these entries.
- `CONFIRMED` against two PS2 frames supplied by the owner (ambient and flash, from a video; `samples/local/exp-005/ps2-*.png`): the PS2 draws the cold tint and the blue beam. On the 4:3 centre of each frame the blue/red ratio is, ambient, PS2 1.28, D3D 1.10, OpenGL 0.74; flash, PS2 1.78, D3D 1.80, OpenGL 0.89. D3D with the post filter matches the console and OpenGL is the outlier, so VD-01a and VD-01b are not D3D defects.
- `OPEN`, low confidence (flash timing not aligned between single frames): D3D lights 47 and the right of the room more in the flash (luminance 71 against 43), and lacks the PS2's faint residual glow at the top of the window in ambient light (25 against 9). Which post passes carry the beam, the glow and the tint; whether the other D3D-only entries (smoke, river dots, indoor rain) differ at `PostFilterLOD 0`, and how they compare with the PS2.

Raw captures: `samples/local/game/contracts-enhanced-capture/`; screenshots: `samples/local/exp-005/` (both ignored).

## EXP-006 · Mission captures of the video scenes (VD-02 to VD-08)

Question: what the D3D renderer draws in the scenes of the remaining entries, before any comparison with `PostFilterLOD 0` or a console.

Setup: the owner's live installation with the 0.4.0 proxy plus the capture diagnostic (`[capture] Enabled=1`, F11), 1920×1080 fullscreen, `PostFilterLOD 2`, `DisableDXT 1`, `WeatherEffects 1`, F10 hint on. Ten F11 captures taken by the owner on 2026-11-28 while playing to each scene of the video. No screenshot of the final image exists (the capture records draws and textures only), so each scene is identified from its textures.

| Capture | Draws | Scene (`INFERRED` from textures) | Entry |
|---|---|---|---|
| `165003-694` | 240 | Romanian exterior: trucks, POLITIA livery, diamond plate | VD-08 area |
| `165130-528`, `165134-703` | 588, 598 | Slaughterhouse: blood decals, tiles, grates, blue and red neon tube texture, smoke sprites | VD-02, VD-03a |
| `165203-277` | 224 | River bank at night in the rain: reeds, foam, water ripples, a white crinkled hull, splash atlas | VD-04 |
| `165446-317`, `165450-025` | 680, 713 | Square at night: POLITIA cars, blue light bar, a tree, a spiked railing | VD-08 |
| `165520-575` | 802 | Rotterdam street: "Dirty Rabbit" neon, motorcycles, POLITIE sign | VD-06 |
| `165910-948`, `170529-564` | 638, 425 | Manor: wood panelling, brick, trees and leaves, window panes, glass streak texture | VD-05 |
| `170501-406` | 953 | Hong Kong: Cheung Chau Fish Restaurant signs, Chinese lettering, paper lanterns | VD-07 |

- `CONFIRMED` every capture has the post-filter chain of EXP-005 (here at 960×540 and 480×270). The river capture runs it more than once per frame.
- `CONFIRMED` one weather system in every rain scene (river, square, Rotterdam, manor, Hong Kong): a splash draw (a 64×128 A8R8G8B8 atlas of 2×4 round soft dots with opaque alpha, one indexed triangle list of 2860–6702 primitives, `SRCALPHA/ONE`, `FOGENABLE 0`, `ZWRITEENABLE 0`, `ZFUNC LESSEQUAL`, no stencil) followed by the streaks (vertex shader handle 0x7, A4R4G4B4 128×128 texture, 1800–16000 primitives in batches of up to 2000, `SRCALPHA/INVSRCALPHA`, fog on).
- `CONFIRMED` stage 0's `TEXTURETRANSFORMFLAGS` stays at `COUNT2` after an environment-map draw (`TEXCOORDINDEX` `CAMERAREFLECTION`): the renderer sets it for the reflection and does not clear it for the next draws with plain texture coordinates. Blended draws with plain coordinates and `COUNT2` occur in every capture (9 to 89 runs per frame), among them the slaughterhouse smoke sprites (`165130` draws 523–530: 1D139270 and 14B54E70, A8R8G8B8 with soft alpha) and the splash draw of the square and the restaurant. The river's splash draw has `DISABLE`. The texture matrix itself is not recorded, so whether the leaked flag changes those coordinates is `OPEN`.
- `CONFIRMED` the smoke sprites keep their soft alpha (A8R8G8B8, 170 and 225 alpha levels), and the streaks have 15 alpha levels (A4R4G4B4). `INFERRED`: `DisableDXT 1` does not reduce these effects to one-bit alpha; the one-bit A1R5G5B5 textures are the opaque or alpha-tested ones.
- `CONFIRMED` the manor windows have a glass-streak layer in D3D: a 12-primitive draw of a 128×64 A1R5G5B5 texture (alpha 255 everywhere, mean brightness 26 out of 255), `MODULATE2X` the vertex colour, `SRCALPHA/ONE`, no texture transform (`165910` draw 543, `170529` draws 349–350), after the pane draw (`SRCALPHA/INVSRCALPHA`, depth write on).
- `CONFIRMED` in the river scene the shiny objects get an additive camera-reflection pass: a texture of bright soft blobs (1CEC3470) over the white crinkled hull (draws 62–63) and a streaked map over a metal surface (64–65), `TEXTUREFACTOR` alpha 0x32 and 0x65. The water itself is a ripple texture drawn additively (118–119, `ZBIAS 3`).
- `HYPOTHESIS` for VD-04: the bright round dots are the splash atlas, drawn unfogged and additively over the water, or the post filter's glow on them; the reflection pass on the hull is a second candidate. `HYPOTHESIS` for VD-02 and VD-03a: the leaked `COUNT2` transforms the smoke sprites' coordinates with the previous reflection's matrix, so they sample a part of the texture and lose their soft edges (refuted in [EXP-009](#exp-009--slaughterhouse-smoke-and-blue-room-vd-02-vd-03): the matrix moves them by one texel). `OPEN`: VD-05, VD-06 and VD-07 need the final image and the `PostFilterLOD 0` comparison before a cause can be named.

Next data: the texture matrices of every stage with a texture transform, and the final frame, in each capture; then P0.8 at the same spots.

Raw captures: `contracts-enhanced-capture/` in the owner's game folder (not in the repository).

## EXP-007 · Fence culling (VD-08)

Question: why the far half of the fence around the tree disappears, and which draws a fix may change.

Setup: isolated copy `samples/local/game` of the hash-matched executable, 1280×720 windowed, `PostFilterLOD 2`, 60 FPS cap, `DefaultScene=<mission>\<mission>_MAIN.gms`. One Escape posted to the game window skips the opening cutscene. Screenshots are `PrintWindow` of the game window.

Cause:

- `CONFIRMED` in captures `165446` (draws 458–461) and `165450` (524–527): the fence is four triangle strips of 12 primitives, FVF `0x152`, `CULLMODE CW`, `SRCALPHA/INVSRCALPHA`, depth write on, no alpha test, with texture `HMC_C1_Metal_38a`, which only the level archive `C01-1` contains.
- `CONFIRMED` static: the renderer culls unless the material has flag `0x80000`, which the engine's own debug text calls "twosided". The OpenGL renderer tests the same flag ([registry](FUNCTION_REGISTRY.md)). `INFERRED`: the defect is in the level data and OpenGL shows it too. `OPEN`: whether the consoles draw the far half.

Replaying a captured view: the capture stores each draw's camera-space position, and the running level's node tree gives world positions. Distances between objects do not depend on the camera, so matching them recovers the owner's camera exactly. A test aid then writes that camera and its cell into the isolated process. It is not part of the proxy; the scripts are in `samples/local/scene-replay/`.

| Capture | Mission | Objects matched | Entry |
|---|---|---|---|
| `165446`, `165450` | `C01-1` | 100 of 155, 73 of 118 | VD-08 |
| `165910`, `170529` | `C03-1` | 230 of 242, 179 of 192 | VD-05 |
| `165520` | `C06-2` (2 of 102 in `C06-1`) | 94 of 102 | VD-06 |
| `170501` | `C08-3` (3 of 102 in `C08-1`) | 86 of 102 | VD-07 |

`INFERRED` from one texture (`HMC_C1_Window_02a`, found only in `C01-2`): the slaughterhouse captures `165130` and `165134` (VD-02, VD-03a) are mission `C01-2`. The river (`165203`) is `OPEN`: its lily texture is in `C03-1`, `C08-1`, `C08-2` and `C08-4`.

Results, original against fix at the same camera:

- `CONFIRMED` without the fix, both square views lack the far half of the fence, as in the video.
- `CONFIRMED` a first version that applied to every one-sided cut-out texture completed the fence, changed nothing visible in `C06-2` and `C08-3`, and **made the manor windows worse**: their second, outer grid appeared behind the inner one and covered the rain. Of 24 more views around the square, the four that differed most showed only lightning and moving soldiers, so no other railing in need of the fix was found; the rest were not inspected one by one.
- `CONFIRMED` the final version, limited to the fence's texture, completes the fence in both views, also with `TextureResolution 2` (64×32), and leaves the manor view as in the original. `DisableDXT 0` still gave an A4R4G4B4 texture, so the DXT3 path is covered only by the decoder test.
- `CONFIRMED` regression in 0.5.0 (2026-12-25), reported by the owner and reproduced at `165446`: with `textures` on as well, the far half was missing again and the log had no `fence texture found` line; with `textures` off it was there. A capture shows the fence as A8R8G8B8 with alpha 0, 16, … 240: its cells differ by 13.4 from the stored pattern, more than the tolerance of 12. The fence had been checked before `textures` existed (EXP-010), and the later runs with every fix on did not look at it. A scan of the 2:1 textures of all 13 archives, with both alpha scales, gives at most 13.8 for the fence and at least 76.5 for any other, so the tolerance is now 24.
- Artifacts of the test aid, `CONFIRMED` to occur equally with the fix off: some black screenshots, and distant walls missing in some runs. Forcing the root cell overflows the engine's handle table and closes the game (`0x6b40fa`).

Raw data: `samples/local/exp-007/` (not in the repository).

## EXP-008 · Main-menu light and rain (VD-01)

Question: why the main menu's lamp is white, its beam thin and its window rain still in D3D, when OpenGL shows an amber lamp and moving rain.

Setup: isolated copy `samples/local/game` of the hash-matched executable, windowed, `PostFilterLOD 2`, 60 FPS cap, `DefaultScene=MainMenu.gms`. `PrintWindow` bursts of the game window from second 10 of the menu, so each run includes one or more lightning flashes of about 0.3 s.

Beam:

- `CONFIRMED` the blur buffers are half the back buffer (`0x5de0d0`). At 640×480 the beam is one soft shape; at 1280×720 and 1920×1080 it breaks into thin rays. `PostFilterLOD 1` and `3` change nothing.
- `CONFIRMED` with the buffers forced to 427×240 at 1920×1080, the beam is as soft as at 640×480. Forcing the quarter-size mask to 213×120 as well changes nothing visible (ambient frames differ by 0.29 of 255).

Colour:

- `CONFIRMED` with the tables of pixel shader `0x776178` bypassed, the lamp is amber and the beam stays blue. Bypassing `0x776338` changes nothing in the menu.
- `CONFIRMED` mean RGB of the lamp at 1280×720: original 68, 66, 66; last table pass left out 67, 52, 35; OpenGL 70, 55, 37.

Rain:

- `CONFIRMED` the running menu has one `ScrollTexture` object, for `HMC_MainScreen_Water_01a`, with a V speed of −0.4 repeats per second. The glass and the light on the floor both use that texture, in two layers each.
- `CONFIRMED` static: D3D's texture setup submits the offset with `SetTransform(D3DTS_TEXTURE0)` and never sets `D3DTSS_TEXTURETRANSFORMFLAGS`; OpenGL's loads the same offset into its texture matrix. This also explains the leaked `COUNT2` of EXP-006: D3D textures scroll only while an earlier reflection draw has left the flag on.
- `CONFIRMED` in flash frames up to 0.3 s apart: the droplets do not move in the original (frames match without any shift) and run down the glass with the fix.
- `CONFIRMED` from the level's vertices, the size of one texture repeat along V and the resulting speed:

| Surface | Layer | Units per repeat | Units per second |
|---|---|---|---|
| Glass | 1 | 143.6 | 57 |
| Glass | 2 | 67.0 | 27 |
| Floor | 1 | 215.9 | 86 |
| Floor | 2 | 52.4 | 21 |

The large drops therefore move 1.5 times faster on the floor than on the glass. That is the level's own data, the same in both renderers. It was left alone at first; since EXP-014 `scroll` gives the floor the window's speed, at the owner's request.

Missions, `scroll` and `menulight` off against on at the owner's captured cameras, two screenshots 0.35 s apart:

- `CONFIRMED` in `C03-1`, mean change of the window glass: 0.00 without the fix in both views, 2.48 and 2.42 with it. The lower part of the room changes by at most 0.13.
- `CONFIRMED` in `C01-1` and `C08-3`: `scroll` finds scrolling textures in each, and the views look the same.
- Corrected by EXP-012: this entry said that nothing moves on the red shop windows of `C06-2` and that `scroll` is not the answer to VD-06. That run pressed Escape to skip a cutscene, but `C06-2` has none, so the pause menu froze the scene.
- `CONFIRMED` in the log of all four missions: `menulight` never leaves the colour tables out.
- Some second screenshots came out black. They were left out of the comparison, and the manor views were repeated.

`OPEN`: normal play in the live game, and the PS2's wider beam.

Raw data: `samples/local/exp-008/` (not in the repository).

## EXP-009 · Slaughterhouse smoke and blue room (VD-02, VD-03)

Question: why the smoke of mission `C01-2` is grey in D3D and blue-green in OpenGL, and which part of the picture gives the blue tubes their halo.

Setup: isolated copy `samples/local/game` of the hash-matched executable, 1280×720 windowed, 60 FPS cap, `glow` on, `DefaultScene=C01-2\C01-2_MAIN.gms`. One Escape skips the opening. The start view is the corridor of the video. `PrintWindow` screenshots; frame captures with `[capture] Vertices=1`.

Corridor, settled camera, mean RGB of the picture:

| Renderer | Whole picture |
|---|---|
| D3D, `PostFilterLOD 2` | 40.1, 49.4, 51.0 |
| D3D, `PostFilterLOD 0` | 30.3, 47.2, 50.2 |
| OpenGL | 31.0, 47.5, 50.2 |

- `CONFIRMED` without the post filter, D3D and OpenGL draw the same smoke. Over three runs each, the smoke area is 40.5, 53.0, 53.9 in D3D and 45.4, 58.9, 59.2 in OpenGL, with a spread of about 3 between runs of the same renderer, because the particles are random. `OPEN`: whether that small difference is real.
- Refuted: the leaked texture transform of EXP-006 (its matrix holds offsets of 1/128, one texel of the sprite), red and blue swapped in the vertices (they are already blue-green, such as `07737F7F`), and smoke that depends on the frame rate (about 110 sprites per frame at 30, 60 and 144 FPS).

The post filter, capture of the start view:

- `CONFIRMED` pixel shader `0x776178` draws three passes. One tints the blurred copy of the scene used for the distance (a level of 64 becomes 65 in red, 87 in green and 92 in blue). One redraws the sharp picture through the tables below. One copies the scene for the glow with neutral tables.
- `CONFIRMED` the second pass is the grey one: out = 0.66 × own channel + 0.17 × each of the other two. It predicts 27, 37, 38 for the corridor's wall (22, 39, 43 before it); 27.9, 36.6, 38.4 measured.
- `CONFIRMED` with each `DrawPrimitive` of the filter left out in turn, only that pass brings the colour back: left wall 22.1, 39.4, 43.2.
- `CONFIRMED` static: the renderer keeps four sets of three tables (`0x5de345`), neutral at creation. `INFERRED`: the scene's post filter camera fills them from the level's `PostFilterPalettes` (`0x4a2914`), so the grey is the mission's own data.

Colour tables of the sharp picture at the start of every mission, read at input level 192: gain of each channel and largest mix with another channel:

| Mission | Red, green, blue | Largest mix |
|---|---|---|
| `C00-1`, `C01-1` | 1.00, 1.00, 1.00 | 0 |
| `C01-2` | 0.66, 0.66, 0.66 | 0.17 |
| `C02-1` | 0.87, 1.06, 0.95 | 0 |
| `C03-1` | 0.84, 0.84, 1.04 | 0.05 |
| `C06-1` | 1.01, 0.96, 0.96 | 0.04 |
| `C06-2` | 1.00, 1.00, 0.91 | 0 |
| `C07-1` | 1.00, 1.00, 1.05 | 0.07 |
| `C08-1` | 0.96, 1.00, 1.00 | 0 |
| `C08-2` | 0.92, 0.99, 1.03 | 0.03 |
| `C08-3` | 1.00, 0.99, 0.89 | 0.03 |
| `C08-4` | 1.06, 1.08, 1.02 | 0.10 |
| `C09-1` | 1.01, 1.01, 1.01 | 0.02 |

Every mission has its own grade and only the slaughterhouse is strongly grey, so the fix names its tables instead of dropping the pass everywhere.

Blue room: the running level's node names give the positions of the neon tubes (`PC050__Neon_01_01`) and smoke planes (`FC050_Smoke_01_01` to `_03`). A test aid places the camera there. Mean RGB of four views, original, fix, and `PostFilterLOD 0`:

| Camera, looking at | Original | `smoke` on | No post filter |
|---|---|---|---|
| 850,130,2250 → 200,420,900 | 27, 37, 43 | 20, 39, 51 | 15, 29, 37 |
| 150,130,2250 → 800,420,900 | 28, 39, 44 | 19, 41, 51 | 14, 29, 36 |
| 850,130,700 → 200,420,2100 | 24, 36, 40 | 17, 38, 47 | 13, 24, 30 |
| 500,130,1500 → 100,420,700 | 28, 37, 44 | 20, 39, 51 | 17, 34, 45 |

- `CONFIRMED` the tubes are pale with a halo in the original, blue with a halo with the fix, and blue without a halo without the post filter.
- `CONFIRMED` in seven views of the mission, corridor and other rooms included, the grey tables are always the same.
- `CONFIRMED` with the fix on, each mission and the main menu started once: the log reports the grey tables in `C01-2` only, and `menulight` still works in the menu.
- The test aid does not work with OpenGL in this room (walls missing), so the blue room is compared with D3D at `PostFilterLOD 0`. In D3D, views after some starting positions also lack walls, with and without the fix; those runs were repeated.

`OPEN`: normal play, a console frame of either scene, and moments when the game animates its colour tables.

Raw data: `samples/local/exp-009/` (not in the repository).

## EXP-010 · Stepped light beam in the club (VD-09)

Question: why the light beam over the dance floor of `C01-2` ends in blocky steps, and whether a fix causes it.

Setup: as in EXP-009, camera at 1450,400,1950 looking at 1430,130,1150.

- `CONFIRMED` the steps are in the original with every fix off, and stay with `smoke` and `glow` on and with `PostFilterLOD 0`. They are not a side effect.
- `CONFIRMED` in a frame capture: 66 additive sprites share one 128×128 A4R4G4B4 texture whose colours move in steps of 17. It matches `HMC_FX_DiscoGlow_01a`, stored in the level as DXT3 with 281 different colours.
- `CONFIRMED` static: the renderer uses DXT textures directly unless its `DisableDXT` flag is set (`0x5ef744`, `0x5ef760`). With the flag, `0x5eef90` unpacks DXT3 to A4R4G4B4 and DXT1 to A1R5G5B5, and to A8R8G8B8 only if those formats are missing.
- `CONFIRMED` static: the renderer reads that option by asking whether the key exists (`0x6cb77f`) and ignores its value. `DisableHWTnL`, `DisableVSync`, `DisableTrilinearFiltering` and the other switches in that list are read the same way, `DisableHWTnL` with an extra test. This also explains why `DisableDXT 0` gave an A4R4G4B4 fence texture in EXP-007.
- `CONFIRMED` at runtime: `DisableDXT 1` and `DisableDXT 0` give the same steps. Without the line, or with the line and the `textures` fix, the beam is smooth.
- `CONFIRMED` with `textures` on, the main menu and the start of all 13 missions run. In the club the process holds 246 MB instead of 225 MB, and at the start of `C08-1` 263 MB instead of 230 MB.
- One start of `C08-1` with `textures` on crashed 63 ms after Escape skipped the cutscene: access violation at `0x6e985f`, in the sound thread's Ogg Vorbis decoder. It did not come back in 34 more starts, 17 with the fix and 17 without. `CONFIRMED` static: closing a stream (`0x67e110`) and decoding it (`0x67de90`) take no lock. `INFERRED`: the game closed the cutscene's music during a decode, which does not involve textures. `OPEN`: the same crash with the fix off.
- The club's lights pulse, so single screenshots differ in brightness with and without fixes. With `smoke` on, its colours match `PostFilterLOD 0`.

What the 32-bit textures lose (2026-12-25, asked by the owner after the fence of EXP-007):

- `CONFIRMED` static: the unpacker (`0x631950` for DXT1, `0x632100` for DXT3) shifts the 5 and 6 bit colours and the 4 bit alpha up and leaves the low bits at zero. `CONFIRMED` in a capture of `C01-1`, 68 textures against an exact decode of the level: colours end at 252 instead of 255 and are 2 to 3% darker on average, DXT3 alpha ends at 240.
- Computed from the level's data, the light `HMC_FX_DiscoGlow_01a` keeps, colour times alpha: 88% in 16 bits, 91% in 32 bits.
- `CONFIRMED` in the game, median brightness of the picture over 11 seconds with every fix on, 1280×720 window, one run each at the same time of the mission:

| Textures | 1450,400,1950 → 1430,130,1150 | 1430,220,1100 → 1450,200,1950 |
|---|---|---|
| 16 bits (`textures` off) | 43.0 | 66.4 |
| 32 bits (`textures` of 0.5.1) | 42.7 | 69.0 |
| Compressed, line removed (two runs) | 44.1, 44.3 | 72.5, 72.7 |
| Compressed, by the patch at `0x5ef763` | 44.1 | 72.7 |

- The lights pulse between 33 and 53 in the first view and by 2 in the second, so the second is the better measure. The sprites, the smoke and the beam look the same in all four.
- `CONFIRMED` the fence of `C01-1` is recognized in its original DXT3 form and drawn whole at both views of EXP-007.
- `CONFIRMED` with the patch and every other fix on, the main menu and all 13 missions start.

`OPEN`: normal play, and whether other defects of the list come from the reduced textures.

Raw data: `samples/local/exp-010/` (not in the repository).

## EXP-011 · Widescreen view and its edges

Question: why the owner sees a cramped, "square" view at 1920×1080 with `aspect` on and the field of view at 100% (2026-12-25), and whether a wider one still loses scenery at the edges.

Setup: isolated copy, 1280×720 window (1280×540 for 21:9), `aspect` and `settings` on. The edge test uses `PostFilterLOD 0` and `WeatherEffects 0`, levels the gameplay camera and turns it on the spot in 12 steps of 30° (test aid: camera matrix overridden in process memory). Every direction outside the original 4:3 view is compared with the same direction near the centre of the next view. As a control, the same process then gets the stock frustum builder, portal calls and level-of-detail angle back, and the turn is repeated.

- `CONFIRMED` cause: since 2026-11-26, 100% kept the authored 67.4° across the wide screen and cut the height of view to 75% at 16:9. The README, the INI and the installer already promised the original height.
- Later the same day the owner found the new default too wide, so 100% is the authored angle again and what this experiment calls 100% is now 133% (see [`aspect`](FIXES.md#aspect)). The percentages below are the old ones.
- `CONFIRMED` after the change, at 16:9 and 100%: `m11=1.124578 m22=1.999249`, 83.3° across and 53.1° high.
- `CONFIRMED` no scenery is missing at 140%, 102.5° across. Share of 12-pixel blocks that differ, with the fix and in the control:

| Mission | With the fix | Stock culling |
|---|---|---|
| `C01-1` | 0.0% | 3.3% |
| `C02-1` | 0.1% | 1.0% |
| `C03-1` | 0.4% | 5.0% |
| `C06-2` | 0.2% | 11.6% |
| `C08-1` | 0.6% | 9.7% |
| `C09-1` | 0.9% | 10.0% |
| `C03-1`, 21:9 window, 117.9° across | 2.0% | 8.9% |
| `C09-1` at 100% | 0.0% | 2.5% |

- `C08-1` and the last two rows were measured with the final build. The others ran before the scales were separated, at 106.2° across. The largest remaining differences were looked at: smoke, fog that thins towards the edges, rain on water and people walking. In the control whole walls, a river bank and a cable reel are missing.
- `CONFIRMED` in the 21:9 window: the first version kept part of the cut (58.7° high at 140%), because the scale s follows the engine's aspect helper and not the back buffer. The final one gives 70.0°, as at 16:9.
- `CONFIRMED` in `C02-1`, `C03-1` and `C08-1` at 16:9: the health meter and the information band stay in place.

`OPEN`: normal play, first-person and scope views, cutscenes, and very wide screens in fullscreen.

Raw data: `samples/local/exp-011/` (not in the repository).

## EXP-012 · Red shop windows and river splashes (VD-06, VD-04)

Questions: what is wrong with the red shop windows of `C06-2`, and what the bright dots on the river of `C03-1` are.

Setup: isolated copy, 1280×720 window. Shop windows at the owner's camera (capture `165520`) without pressing Escape, since `C06-2` has no cutscene and Escape opens the pause menu. River at the start of the mission, after its cutscene.

Shop windows:

- `CONFIRMED` the level's scrolling textures include `HMC_C6_Water_03a`, the additive rain layer on both panes (V speed 0.4), and `HMC_C6_Plastic_10b`, the string of lights around the left window (U speed 3).
- `CONFIRMED` without `scroll` nothing moves on the glass (correlation with a downward shift 0.11). With it the rain runs down at about 35 pixels per second (0.65 over 161 pairs of frames), and the lights run. It is the defect of VD-05 and VD-01b.
- This corrects EXP-008, whose run had opened the pause menu.

River:

- `CONFIRMED` D3D shows the dots at `PostFilterLOD 2` and at `0`, so they are not the post filter's. OpenGL shows none.
- `CONFIRMED` in a frame capture and in the routine's own input: the dots are the rain's splashes. Their picture is `Rain_Splasha`, a sheet of small splash shapes, and `0x5d9a90` draws them on the river's splash triangles, at the height of the water's surface.
- `CONFIRMED` static: OpenGL's version of that routine (`0x6bd110`) returns at once.
- `CONFIRMED` each splash is centred on the surface, 22 units across. The river's water is drawn after the splashes, additively and without writing depth, so their lower halves stay visible. On the street of `C06-2` the ground hides them.
- `CONFIRMED` by changing the four numbers in the running game, then with the `splash` fix: with the lower half cut off, the balls become small splashes.
- `CONFIRMED` on the street of `C06-2` with the fix off and on: the splashes on the pavement and the road have the same shape and size.
- `CONFIRMED` with `splash`, `scroll`, `smoke` and `textures` on, the main menu and all 13 missions start. The white start of `C01-1` is the same with `splash` off. `C08-4` has no cutscene either: Escape opens its pause menu.

Xbox 360, from a 12-second recording by the owner (1920×1080) that begins at the same start view:

- `CONFIRMED` the river has the same whole balls. Mean per frame on the same stretch of river: 15.4 on the Xbox 360, 19.1 on the PC. On the bank the ground hides their lower half there too.
- `CONFIRMED` the balls are round there (height to width 1.16) and flat on the PC (0.83), whose original lens stretches the picture.
- `CONFIRMED` in the recording more than half of the picture is black (54% of the pixels below 3 of 255, against 3% on the PC), and the boat and the banks can hardly be seen. `OPEN`: whether the console or the recording darkens it.
- `INFERRED`: the balls are the game's own design flaw, shared by both versions, and not a fault of the PC's D3D renderer.

`OPEN`: normal play, the PS2's river, and water in other missions.

Raw data: `samples/local/exp-012/` (not in the repository).

## EXP-013 · Rain inside the restaurant (VD-07)

Question: why it rains inside the restaurant of `C08-3` in D3D and not in OpenGL.

Setup: isolated copy, 1280×720 window, the owner's camera (capture `170501`), recordings of two to three seconds. The measure is the share of pixels that leave their median over time, in three areas of the room: the wall above the right window, the bench and wall below it, and the left wall. `C08-3` has no cutscene: Escape opens the pause menu and stops the rain, so it was not pressed.

- `CONFIRMED` reproduced: streaks fall in front of the wall between the two windows, the bench and the left wall, at `PostFilterLOD 2` and at `0`.
- `CONFIRMED` static: `0x5d88c0` chooses between a routine with a vertex shader (`0x5ebdd0`, D3D only) and the shared one (`0x6d1b70`). The game passes both the same parameters, among them clip planes. Only the shared one reads the planes.
- `CONFIRMED` at runtime: in the restaurant the game passes six planes and nine cells of 1000 drops. The nearest cells reach into the room. The shader routine draws all 9000 triangles; the shared one draws about 2200.
- `CONFIRMED` discriminator: with the ini key `DisableVertexShader`, D3D uses the shared routine and it no longer rains inside. The rain behind the windows stays (6.0% of their pixels, 6.2% before).
- `CONFIRMED` with the `indoorrain` fix, three seconds each, all other fixes off: 1.09, 1.38 and 0.05 permille before, 0 in all three areas after. With every fix on, the only movement left is outside the windows.
- Ruled out: the index offset of the shader routine's other branch (see the [function registry](FUNCTION_REGISTRY.md)). Correcting it changed nothing here, since streaks take the branch that has it right.
- `CONFIRMED` the haze of the room is the post filter: with `PostFilterLOD 0` the walls are neutral and the windows clear, as in the video's OpenGL frame.
- `CONFIRMED` outdoors the planes are the camera's view, limited in depth, also with `aspect` and a 140% field of view. Share of streak pixels without and with the shared routine: 3.84% and 3.10% on the street of `C06-2`; 3.94% and 3.40%, then 4.04% and 3.18%, on the river at 140%. Drops close to the camera look like wide pale bands with both.
- `CONFIRMED` the menu and all 13 missions start with the fix. `C08-4` was still black after 16 seconds; after 22 it shows its picture with and without the fix.
- `CONFIRMED` EXP-008's note that `scroll` changes nothing at this view holds without the pause menu: the same share of moving pixels on the glass (7.5% and 7.2%).

`OPEN`: normal play, other rooms with windows, and the same view in OpenGL, where the test aid cannot place the camera in the room.

Raw data: `samples/local/exp-013/` (not in the repository).

## EXP-014 · Shadows darkened twice and the Enforcer's scope (VD-10, VD-11)

Question: what is behind "incorrect shadow depth" and "sniper reticle overlapping with world", two defects that [issue 1](https://github.com/VictorG238/ContractsEnhanced/issues/1) quotes from PCGamingWiki. The third part answers the owner's request about the floor of the main menu.

Setup: isolated copy, 1280×720 window, 2026-12-25.

Shadows, at the start of a mission, comparing in one run the picture with the shadow against the same picture without it:

| Mission | Pixels darkened twice, original | With `shadows` | Darkened once, original | With `shadows` |
|---|---|---|---|---|
| `C06-2` (cobbles over asphalt) | 7123 | 69 | 2074 | 6198 |
| `C02-1` (one layer) | 104 | 196 | 5724 | 5713 |

- `CONFIRMED` a shadow leaves 0.67 of the light on one layer and 0.45 (0.67 × 0.67) where two layers receive it. The few pixels left are at the edges of the character, who breathes between one picture and the next.
- `CONFIRMED` in `C08-3` and `C08-1`: no strong shadow at the start, and no difference beyond the outline of the breathing character.
- `CONFIRMED` two first versions of the fix removed the shadow altogether. The engine draws the outline with `COLORWRITEENABLE 7`, so its alpha stayed 0, and its start routine puts that state back after a hook that runs before it. The native test now reproduces both.
- `CONFIRMED` OpenGL draws no character shadows.

Scope, in `C03-1` with the rifles of the "GiveAll" cheat:

- `CONFIRMED` with the Enforcer, looking down at the river: no cross in D3D, a cross with `reticle`, a cross in OpenGL. The owner tried the other rifles in the same copy, and all show theirs.
- `CONFIRMED` in a captured frame: the scope is eight draws, #126 to #133. All use `ZFUNC ALWAYS` except the cross (#128, 91 triangles, 505 units ahead), with `LESSEQUAL`.
- `CONFIRMED` its world matrix is a quarter turn about X with the position (0, 0, 505). A first version of the fix expected no turn and did nothing.
- `CONFIRMED` near plane 50 for the scene and 5 for the scope: 1 − 5/505 = 1 − 50/5050, so the cross fails the depth test against anything within 5050 units.
- `CONFIRMED` in `C08-3` with the fix switched off in memory and the scene's camera moved towards the signs across the street: far from them the cross is whole, at medium range the ground cuts off its lower arm, and close to them it is gone. With the fix on it is whole every time.

Floor of the main menu, seven captured frames during two lightning flashes with the changed `scroll`:

- `CONFIRMED` from one frame to the next the floor's offsets move 0.665 and 1.279 times as far as the window's, without error in the five decimals printed, also across restarts of the offset. The window's rain falls at 60 pixels per second before and after.
- The rain's light on the floor is too faint to follow in screenshots, so its speed on the screen is not measured.

- `CONFIRMED` with every fix on, the menu and all 13 missions start.
- `CONFIRMED` some starts of `C08-2` stay black for more than 17 seconds, with and without the fixes (1 of 5 and 1 of 6 between seconds 11 and 17). `INFERRED`: the opening film goes on when Escape comes at the wrong moment. `PrintWindow` also returns a black picture now and then while the window shows the game; `BitBlt` from the window does not.
- Test mistake: scenes `C04-1` and `C05-1` do not exist. Asked for a missing scene, the game stops at `int3` (`0x42922b`) two seconds after the start.

`OPEN`: normal play, shadows in mirrors and their cost per frame, and why OpenGL shows the cross.

Raw data: `samples/local/exp-014/` (not in the repository).

## EXP-015 · Still smoke over the club's lamps (VD-12)

2026-12-25, isolated copy, mission `C01-2`, 1280×720 in a window. The owner pointed at the floor lamps of the lounge beside the dance floor. In the level they are tables (`FC050_MTable_C`) with smoke cards (`FC050_Smoke_01`, `FC050_Smoke_02`) above them.

- `CONFIRMED` in a captured frame: each card is 9 vertices and 12 triangles with a 128×64 texture of clouds, drawn with a vertex shader. The stage 0 texture matrix carries an offset of (0.470, 0.109) at that moment.
- `CONFIRMED` in memory: one of the level's `ScrollTexture` objects, `HMC_C1_Test_FX_Glow_03a`, has the speeds 0.03 and 0.07. `INFERRED`: it is the clouds' texture, because no other object of the level moves at such speeds in both directions, apart from the backdrop.
- `CONFIRMED` static: the shader (`0x77ac50`) starts with `dp4 oT0.x, c5, v3` and `dp4 oT0.y, c6, v3`, and `c5` and `c6` are the first two columns of the texture matrix. The engine puts the offset in the matrix's third row, as the fixed pipeline wants it for two coordinates. A vertex shader receives (u, v, 0, 1), so the third component multiplies the offset by 0.
- `CONFIRMED` by changing only the two operands to `v3.xyww` in the memory of the copy: the smoke moves.

Change of brightness over 24 frames from a still camera, mean of each pixel's range (0 to 255), with every other fix on:

| Area | `scroll` off | 0.5.1 `scroll` | New `scroll` |
|---|---:|---:|---:|
| Smoke over a lamp | 2.10 | 2.08 | 6.94 |
| Tiled wall beside it | 2.10 | 2.12 | 2.14 |
| Smoke in the lounge above | 0.77 | – | 8.06 |

- `CONFIRMED` the smoke keeps its brightness (78.2 before, 78.8 after).
- `CONFIRMED` OpenGL moves the smoke at the same lamps: 4.1 in the smoke, 0.0 on the wall and the lounger.
- `CONFIRMED` with every fix on, the menu and all 13 missions start. Some starts of `C01-1` stay black for more than 30 seconds, with and without `scroll`, as in `C08-2` (EXP-014); others show the asylum after 14 seconds, also with and without it.

`OPEN`: the owner's check in normal play, and smoke cards of other missions.
