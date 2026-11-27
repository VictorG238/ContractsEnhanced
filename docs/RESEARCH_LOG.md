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
