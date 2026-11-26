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
