# Fix catalog

The reference is Hitman 2 Enhanced 0.9.0 at [d475810](https://github.com/VictorG238/Hitman2Enhanced/tree/d475810729c87c617d7c6e6945229afb8e74ba80). The Contracts findings below apply to Steam 1.0.0.175, build 172034, with executable SHA-256 `189f8ce2e40603db1387266e960fcf102c479ad4de83d31b1cbfe3647b6cd702`. Addresses are preferred VAs at image base `0x400000` unless marked RVA.

`CONFIRMED` specifies whether the evidence is static or runtime. `INFERRED` identifies a consequence of the evidence. `HYPOTHESIS` is a candidate explanation. `OPEN` identifies work awaiting evidence.

## Registered fixes

### `framelimit`

- Successful Direct3D 8 `Present` calls are paced using QPC deadlines and a waitable timer. A frame that overruns a full period resets the schedule. The cap uses the public D3D8 interface.
- The installer enables the fix at the monitor refresh rate (`MaxFps=0`, the shipped default since 0.3.0). Set `MaxFps` to a fixed value from 15 through 1000, `0` for the monitor refresh rate with a 60 FPS fallback, or `-1` for unlimited. Restart the game after edits.
- `Present` pacing changes frame cadence. Glacier's integer clock and other simulation consumers still use their own native calculations. OpenGL has a separate presentation path.
- `CONFIRMED` in isolated first-mission runs at 15, 60, 144 and monitor-selected 144 FPS.
- Code lives in `src/fixes/framelimit.{h,cpp}`, `src/fixes/registry.cpp`, and `src/proxy/d3d8_proxy.cpp`. See [the research log](RESEARCH_LOG.md) for runtime evidence and remaining tests.

### `timer`

- The fix carries fractional 1/1024-second ticks across updates of the main clock. The redirect writes only the naturally aligned relative operand of the native conversion call, using the Contracts-specific build and byte context. See [Clock evidence](#clock-evidence).
- On by default since 0.3.0 in the shipped INI and the installer, after the EXP-004 matrix. Set `[timer] Enabled=0` for the native clock. On another executable the hash check leaves the native clock in place. Individual simulation, audio, animation and input consumers can have their own conversions.
- `CONFIRMED` in the isolated native harness at 30, 60, 144 and 3000 FPS. Checks cover the x87 calling convention, preservation of the original delta, exceptional inputs, and rejection of unexpected call bytes and targets.
- `CONFIRMED` in the first mission. The clock averaged about one game second per wall second at 60 FPS, 144 FPS and with the cap disabled. Longer gameplay, cutscenes, animation, physics and input are `OPEN`. See [EXP-003](RESEARCH_LOG.md#exp-003--fractional-clock-accumulation).
- `CONFIRMED` again for 0.3.0 at 60, 144, 240 and about 1500 FPS: within ±0.1% with the fix, against 0.98 at 60–144, 0.9375 at 240, 0.703 at 360 and near zero above 1024 FPS without it. The `[sys+0x38]` and `[sys+0x14]` clocks follow the main clock. See [EXP-004](RESEARCH_LOG.md#exp-004--frame-rate-and-clock-matrix-for-030).
- Code and tests live in `src/fixes/timer.{h,cpp}` and `tests/native/timer_test.cpp`.

### `settings`

- F10 opens the mod's Direct3D 8 settings panel in the focused game window. Arrow keys and Enter, mouse buttons and the wheel operate the panel. F10 or Escape closes it. A help line describes the selected row.
- Resolution lists the primary display's 32-bit modes from `EnumDisplaySettingsW` plus the configured size. Display mode toggles the bare `Window` key. Both are written atomically to `HitmanContracts.ini` beside the executable and applied again at process exit, then take effect after a restart. The first change records the original `Resolution` and `Window` lines in `[original]` of `contracts-enhanced.ini`. The keys follow the parser in [Resolution evidence](#resolution-evidence).
- Field of view sets the gameplay camera's angle live, from 70% to 140% of its horizontal tangent in 5% steps, and saves `[settings] FovPercent`. The label shows the equivalent angle for the 70-degree default camera. The row reads `Unavailable` when the engine patch is not installed. See [Camera field of view](#camera-field-of-view).
- `CONFIRMED` in the game: the earlier D3D-only field of view saved each step but changed nothing in the menu, and could not widen without exposing culled scenery. The projection setter at `0x5e6780` also skips `SetTransform` when its cached matrix is unchanged. The engine-camera patch replaces both approaches.
- `CONFIRMED` in `tests/native/settings_test.cpp`: every row is driven through the panel's input handler against temporary INI files. The test covers resolution stepping and wrap-around, the recorded `[original]` lines, toggling `Window`, field-of-view limits and persistence, frame-rate steps, defaults, re-applying the game INI at exit, and closing.
- The page is painted with GDI at screen pixels into a power-of-two texture (up to 2048 wide) and drawn 1:1. It follows the game's menus: slate-blue surfaces, silver rules, small-caps labels, and CONTRACTS in the logo's red.
- The FPS row offers the reference project's monitor refresh, 30, 60, 75, 90, 120, 144, 165, 240, 360 and unlimited presets. Changes reconfigure the existing pacer and save the selected value in `contracts-enhanced.ini`. Defaults selects the monitor refresh rate and a 100% field of view.
- `OPEN`: in-game check of the resolution and display mode rows, and whether the game rewrites `HitmanContracts.ini` at exit.
- The panel reads keyboard press edges from the window's message queue and consumes native DirectInput keyboard and mouse data while open. The game keeps running. The overlay restores Direct3D device state after drawing and releases its cached texture before reset.
- `[settings] Enabled=1` enables the panel. It is selected by default in the installer. [Installation guide](INSTALL.md)

### `aspect`

- Corrects the gameplay camera's proportions inside the engine's camera packet; the proxy no longer changes any D3D matrix. With `[aspect] Enabled=1` the horizontal angle stays and the vertical angle matches the screen, so geometry is no longer stretched horizontally.
- `CONFIRMED` static (REA evidence `ev_bac189d7…`): at full viewport the perspective builder `0x5e64c0` computes the half-width as `near·tan(fov/2)` and the half-height as `near·tan(fov/2)·(H/W)·helper·[packet+0x124]`. The aspect helper `0x6cec10` returns `0.75·w/h` (`[0x70e810]`), where w, h are the back buffer when the fullscreen byte `[g_pSysInterface+0x5c]` is set and `GetSystemMetrics(SM_CXFULLSCREEN/SM_CYFULLSCREEN)` otherwise, after dividing a width of three or two heights by 3 or 2. So `m22/m11 = 1 / (0.75·(w/h)·(H/W)·[packet+0x124])`.
- `CONFIRMED` static: `[packet+0x124]` is set at `0x623aee` from camera virtual `+0x160`, or to 1.0 at `0x623b1f` when camera flag `0x800000` is set. Both paths reach `0x623b25` (`8B 4F 6C 89 8E F0 00 00 00`), the only branch target in that range; the flags are set again at `0x623b40` before they are read.
- `CameraAspectStub` runs there for vtable `0x7207b0` and multiplies `[packet+0x124]` by `(4/3)·h/w` with SSE, saving XMM0 and leaving the x87 stack alone. The resulting `m22/m11` is the back buffer's W/H in fullscreen, in a window and on ultrawide or triple-width modes. The scale is updated from the back buffer the proxy reports.
- `CONFIRMED` in the game: the 0.3.0 D3D-only version (`m22 = m11 × W/H` at `SetTransform`) left 47's skinned body uncorrected while held weapons were corrected. In the tester's screenshot the hands were 310 px and the weapons 410 px below the screen centre (ratio 1.32, about the 4/3 correction). `INFERRED`: skinned meshes use the engine's own matrix rather than the fixed-function transform.
- `CONFIRMED` in the isolated first mission in a 1280×720 window: the engine submitted `m11=1.499437 m22=2.665666` (exactly 16:9), the held pistol sat in 47's hand, and the main menu stayed at `m11=2.414214 m22=3.007335`.
- `CONFIRMED` earlier in the game: a widening D3D-only Hor+ exposed culled scenery, and correcting every stock lens cropped the main menu's 3D logo. The class-based engine patch avoids both. `OPEN`: cutscene and scope cameras use other classes and keep the 4:3 stretch, and the culling vertical extent stays at the stock value, a superset of the corrected view.
- `CONFIRMED` in `tests/native/fixes_test.cpp`: the scale yields the back buffer's proportions for fullscreen 16:9, ultrawide, triple-width and windowed inputs, and the stub scales only the gameplay camera, keeps the original copy and preserves XMM0.

### Camera field of view

- `CONFIRMED` static: the camera packet constructor at `0x623a50` copies the ZCAMERA angle at `0x623a81` (`8B 4F 58 89 8E 04 01 00 00`: `[edi+0x58]` → `[esi+0x104]`). The D3D perspective builder (`0x5e64c0`, at `0x5e65c5`) and a scene setup at `0x6c04f0` that computes `fptan` from the same field (at `0x6c0501`) both read the packet. `INFERRED`: changing the copy keeps drawing and culling consistent.
- `CONFIRMED` static (REA Ghidra evidence `ev_ea95695d…`, `ev_fdabcef1…`): `ZHM2CameraClass` registers at `0x4ee720` with ClassInfo `0x799d08` (export RVA `0x399d08`). Its factory `0x4ee950` allocates `0x199` bytes and calls the constructor `0x4ee770`, which calls the ZCAMERA base constructor `0x436ae0` and installs vtable `0x7207b0`. Sniper, binocular and night-vision cameras are separate classes.
- The patch replaces those nine bytes with a jump to `CameraFovStub` after the hash, image, protection and original-byte checks, with other threads suspended outside the range. For vtable `0x7207b0` the stub writes `2·atan(tan(angle/2)·FovPercent/100)`. A new angle is converted in C++ with the x87/SSE state saved by `fxsave` and restored by `fxrstor`; repeated angles use integer moves. Other classes keep their angle, and 100% copies it exactly.
- `CONFIRMED` in the isolated first mission at 1280×720: the gameplay camera's authored angle is about 67.4 degrees (`m11=1.499437`). At 135% the engine submitted `m11=1.110694` (= 1.499437 / 1.35) and the screenshot showed complete scenery. The main menu submitted the same `m11=2.414214` at 100% and 135%.
- `CONFIRMED` in `tests/native/fixes_test.cpp` on a replica of the nine bytes: the jump is written and refused on different bytes, the gameplay angle is scaled and cached, other classes and 100% are unchanged, and the proportion correction follows the converted angle.
- `OPEN`: the bottom-left HUD meter moved toward the screen centre at 135% in that capture, so part of the HUD is drawn with the gameplay camera. Cutscene, scope and first-person views need checks.
- `CONFIRMED` in the native test and the proxy smoke test through the system D3D8 runtime: a 320×180 stock lens is submitted with `m11=1.5`, `m22=2.666667`.
- `OPEN`: mission check of the corrected proportions, HUD, map, inventory, cutscene and offscreen draws. Off by default until then.
- Code and tests live in `src/fixes/aspect.{h,cpp}`, `tests/native/fixes_test.cpp` and `tests/native/proxy_smoke.cpp`.

### Proxy diagnostics

- `Direct3DCreate8` resolves its caller through the proxy and Windows compatibility shim modules (`apphelp.dll`, `Ac*.dll`) before fixes check the call site. `INFERRED`: the first 0.1.0 log reported caller `755F1C2F` outside the executable and left the timer inactive, which matches the shim interposition the reference observed.
- At log level 1 or higher, a vectored handler records up to 24 first-chance exceptions with module offsets and code addresses from the stack. It never handles an exception.

### `menuscale` (retired)

- `CONFIRMED` by the tester's 0.2.0 screenshots. Scaling the main-menu projection enlarges the options and reframes the animated character and set.
- Since 0.2.1 the main menu and cursor use their native paths even if an old INI enables `menuscale`. UI-only scaling with matching hit testing remains `OPEN`. [Camera and UI research](experiments/EXP-002_camera_aspect/README.md)

## Reference inventory and Contracts disposition

All nine reference fixes are registered in `src/fixes/registry.cpp`. The 0.9.0 **ZIP** enables `resolution`, `menuscale`, `framelimit`, `timer`, and `settings`; HD fonts are generated locally by the installer. The reference's prose catalog predates some of those defaults. [Reference fix registry](https://github.com/VictorG238/Hitman2Enhanced/blob/d475810/src/fixes/registry.cpp) · [Reference packager](https://github.com/VictorG238/Hitman2Enhanced/blob/d475810/tools/package_release.py)

| Reference module | Hitman 2 Enhanced behavior and evidence | Contracts disposition |
|---|---|---|
| `resolution` | Patches the hashed renderer's fullscreen width buckets and incorrect height, confirmed at 1080p fullscreen. | `CONFIRMED` static and runtime: the built-in window setup and D3D8 startup use the supplied width and height. The reference's snapping patch is unnecessary on this build. Fullscreen support depends on the display mode. |
| `horplus` | Rescales gameplay projection for fixed vertical FOV. This also shifts HUD and map elements that share the matrix, so it is experimental. | A matrix-only Hor+ exposed culled scenery in the game. 0.3.0 ships the narrowing [`aspect`](#aspect) correction instead, off by default. `OPEN`: a real Hor+ through the engine camera and its culling view. |
| `timer` | Carries fractional 1/1024-second ticks at one game-clock conversion. The reference confirms clock drift and recovery with a runtime watcher. Other consumers still have independent conversions. | Ported and on by default since 0.3.0. `CONFIRMED` static and runtime: Contracts reproduces the truncation and the fix corrects the measured clocks from 60 to about 1500 FPS (EXP-004). The function address and call-site alignment differ from the reference. |
| `menuscale` | Scales the centered 640×480 interface and compensates for the cursor via engine and ZWINDOWS input paths. It excludes loading and map screens and special-cases in-mission briefing. The inventory shared the pause path and regressed in 0.8.1. | `CONFIRMED` static: the main menu centers a 640×480 layout and the map uses separate resolution-dependent coordinates. Local MainMenu and InventoryMenu ZIPs both contain GMS, PRM, TEX, and ZGF entries. `OPEN`: active render passes, hit tests, and cursor coordinate space. See [UI layout evidence](#ui-layout-evidence). |
| `settings` | F10 D3D8 overlay with GDI text, DirectInput capture, saved settings, native INI resolution/display changes, projection FOV, and live FPS selection. | Since 0.3.0 the F10 panel covers resolution, display mode, live field of view, live FPS, defaults and help text, matching the reference's rows. |
| `hdfonts` | Re-rasterizes per-scene bitmap pages using locally embedded TrueType/font tables from TEX/PRM/ZGF and substitutes matching D3D textures. Menu, load list and briefing sample confirmed. Some fonts lack a matching embedded outline. | `CONFIRMED` static: corresponding container member extensions and the ZTTFONT class-info export exist. `OPEN`: formats, actual glyph sources, texture lifetimes, and whether the UI needs a sharper font at the eventual scale. |
| `keyhole` | Bridges mouse input to the native scope-camera path, extends the mode-3 viewport to fill the mask, and samples nearby collision to limit steering. Steam and retail patches are experimental. | `CONFIRMED` static: Contracts already implements the original mouse movement path and requests a full-height viewport in mode 3. A port of those two changes would duplicate native behavior. In-game steering, alignment and collision remain `OPEN`. |
| `axebreak` | Experimental scene-specific use of the native impact handlers for a surveillance monitor and three escape panes in two Silent Assassin missions. | The reference's target IDs are specific to those missions. `OPEN`: whether an equivalent melee/prop mismatch exists in Contracts. |

[Reference fix catalog](https://github.com/VictorG238/Hitman2Enhanced/blob/d475810/docs/FIXES.md) · [Reference experiments and known issues](https://github.com/VictorG238/Hitman2Enhanced/blob/d475810/docs/INDEX.md)

## Resolution evidence

- `CONFIRMED` static: the `Resolution` literal at `0x75b058` reaches the option lookup through `g_pSysInterface`'s vtable at `0x41d870`. The parser stores width at `[sys+0x71]` and height at `[sys+0x75]` via `0x41d886` and `0x41d8c8`. On a missing key, it reads the primary screen dimensions via `GetSystemMetrics`. The `Window` key at `0x75af84` clears fullscreen byte `[sys+0x5c]` when present.
- `CONFIRMED` static: the shared window setup at `0x6d1380` is called directly by D3D at `0x5e6f63` and OpenGL at `0x5f77c3`. It saves both requested dimensions at `[sys+0x79/+0x7d]`. For fullscreen, the branch at `0x6d1483` (`74 18`) uses the requested rectangle at the origin, and `0x6d1544..0x6d154c` passes the same width and height to the renderer. Windowed mode uses the measured client rectangle for the resize call.
- `CONFIRMED` static: native D3D startup copies `[sys+0x71/+0x75]` at `0x5e3bf8` and `0x5e3c03` into the first two DWORDs of the `D3DPRESENT_PARAMETERS` passed to `IDirect3D8::CreateDevice` at `0x5e3e68`. There is no fixed width bucket or 1600-wide cutoff in either traced path. Mode support still depends on the adapter and driver.
- `CONFIRMED` static: the installed engine includes both renderer factories. The selector at `0x41c9c4` and `0x41c9e4` calls `CreateD3DDll` and `CreateOGLDll` inside the executable. In this build the renderer strings still have the old DLL names.

Reproduction on a matching executable uses `llvm-objdump -d --x86-asm-syntax=intel` with `--start-address` and `--stop-address`, for example `0x6d1380..0x6d15fe` for window setup and `0x5e3b73..0x5e3e6b` for device parameters. Confirm the mode with both requested and returned back-buffer dimensions in the proxy log.

The isolated D3D8 runs accepted `1920×1080` and `800×600` fullscreen modes and `1920×810` in windowed device creation. An isolated `1280×540` window rendered the first mission at 60 FPS with both fixes enabled. The native runtime returned `D3DERR_INVALIDCALL (0x8876086c)` for `2560×1080` fullscreen on the test adapter after receiving the requested dimensions.

## Aspect evidence

- `CONFIRMED` static: the `ZCAMERA` constructor at `0x436b5c` initializes `[camera+0x58]` to 70 degrees in radians. The packet constructor at `0x623a50` copies it to `[packet+0x104]`. The perspective builder at `0x5e64c0` computes the tangent of half that angle via `0x5e65d5`.
- `CONFIRMED` static: the builder calls renderer slot `+0xe4` at `0x5e65aa`. The slot resolves to `0x6cec10` in the D3D renderer vtable `0x72b110`. For an ordinary 16:9 mode and the default renderer aspect branch, that helper returns `0.75 × width/height` via the multiplier at `0x6ceccc`. The builder's own viewport normalization cancels the width/height factor at full viewport, so the centered perspective with camera aspect 1.0 uses a vertical frustum extent equal to 0.75 times the horizontal one. The alternate renderer branch uses a 0.5625 scale at `0x6ceca0`. Its selection in PC gameplay is `OPEN`.
- `CONFIRMED` runtime: the full `1920×1080` viewport presented `m11=1.428148`, `m22=1.904197` at return address `0x5e67c6`. This is the default 70-degree camera's 4:3 projection ratio mapped to a 16:9 viewport. `INFERRED`: the mismatch is enough to produce horizontal stretch in those perspective draws.
- `CONFIRMED` static: the two `WideScreen` literal references at `0x436ed2` and `0x436f6c` query a game object in authored `PANAVISION` and `FORCE43` camera initialization. They select normalized viewport insets. The authored `WIDESCREEN` mode scales its vertical inset using the display aspect. These paths do not alter the generic perspective builder.
- `CONFIRMED` static: the shared projection setter at `0x5e6780` submits the matrix to D3D8 at `0x5e67c0`. The same setter accepts the six-bound frustum from `0x5e68e0` along with matrices from other paths. The logged return address alone cannot identify the view, and the stock camera path can emit an infinite-far projection. `OPEN`: an engine-level camera/UI classifier and which layers actually share the 3D camera.

## UI layout evidence

- `CONFIRMED` in static analysis. `ZWINDOW_MainMenuWindow` registers at `0x56ea20`, and its constructor installs vtable `0x727268` at `0x57058c`. Slot `+0x5c` resolves to `0x56ef60`, which computes `max(0, (width - 640) / 2)` and `(height - 480) / 2` and passes the position to the root geometry at `0x56efbb`. A second position path at `0x56ed12` applies additional child offsets. Both paths use the configured dimensions and position geometry directly.
- `CONFIRMED` static: `ZWINDOW_IngameMap` registers at `0x560dc0`. The map coordinate helper at `0x560e70` converts coordinates via `800/width` and `600/height` using constants at `0x7268f8` and `0x7237d8`. A separate layout update at `0x5613f0` stores `width/640` and `height/448` at `[this+0x210/+0x214]`. Map coordinate transforms and main-menu centering are different fix sites.
- `CONFIRMED` static: the camera packet copies camera flag bit 0 to `[packet+0x138]` at `0x623c4b`. The builder reads it to select orthographic versus perspective bounds at `0x5e65bc`. No evidence makes that flag a complete UI classifier. Match window transitions, draw setup and hit tests before hooking either the canvas or gameplay-camera path.

## Clock evidence

- `CONFIRMED` static: the exported `g_pSysInterface` pointer is at RVA `0x39457c`. The timer function starts at `0x41e1f0`, and QPC is called through IAT VA `0x70d0c4` at `0x41e26d`. The previous counter is `[sys+0x2041]`, QPC frequency is read as a float from `[sys+0x50]`, and `[sys+0x2049]` stores the smoothed double. The x87 code caps the raw delta at 1.0, smooths with weights approximately 0.7 and 0.3, caps the smoothed delta at 0.1, then applies the scale from `[sys+0x1951]`.
- `CONFIRMED` static: the game adds `trunc(dt * 1024)` to the signed 32-bit clock at `[sys+0x28]` and writes float seconds to `[sys+0x2c]`. `0x41e357` loads the verified float constant at `0x70e808`. The call at `0x41e35f` reaches `0x5fc8e0`, which sets x87 rounding toward zero before `fistp` and restores the control word. The reset path at `0x41e4b0` clears both the clock and the smoothing state. The separate converted time written at `[sys+0x14]` via `0x41e250` has a different input source.
- The verified 30-byte sequence at `0x41e351` is `D8 8E 51 19 00 00 D9 05 08 E8 70 00 D8 C9 E8 7C E5 1D 00 8B 4E 28 03 C8 89 4E 28 D9 5E 2C`. The original `E8` opcode sits at the end of an aligned eight-byte block. Its four-byte relative operand starts at `0x41e360`. The reference's aligned eight-byte replacement of the entire instruction cannot be reused verbatim.
- `INFERRED`: with a steady active scene, time scale 1.0, and one update per frame, the unfixed clock advances by `fps * trunc(1024 / fps) / 1024` game seconds per wall second. Predicted rates are 0.9961 at 30 and 60 FPS and 0.9844 at 144 FPS. A constant delta below 1/1024 second yields zero ticks. Runtime jitter can make the measured values differ even at the same average FPS.
- `CONFIRMED` runtime baseline: clock-rate samples were about 0.51 and 0.24 in uncapped windows with presentation running about 974–1148 FPS, and 0.9798 in the capped 144 FPS run.

To compare against the proxy's successful `Present` rate, sample a stable active mission at each cap for at least 30 seconds. Start only the hash-matching isolated process. Confirm base `0x400000` before passing absolute addresses, then run:

```powershell
python -I tools/watch_values.py samples/local/clock-60.log --image HitmanContracts.exe --interval 0.05 --seconds 30 --chain 'clock=0x79457c>+0x28' --chain 'dt:f=0x79457c>+0x2c'
python -I tools/watch_values.py --summarize samples/local/clock-60.log --ticks-per-second 1024
```

Exclude load transitions, resets, pauses and time-scaled scenes from comparisons. Measure animation, input, cutscenes and physics independently. A stable main clock alone leaves other time conversions unverified.

## Keyhole evidence

- `CONFIRMED` static: the scene class registration at `0x4f0e20` binds the scope camera, which places its native update dispatcher at vtable `0x720ce8+0x74`. Its mode-3 check (`[this+0x122]`) at `0x4f1dcc` calls `0x4f1fa0`.
- `CONFIRMED` static: the native mode-3 function branches to `0x4f20ad` when the `UseGameController` flag `[sys+0x6a]` is clear. It obtains positional deltas through `0x4f3c10`, integrates two angles at `[this+0x102/+0x106]` using the factor at `0x720cb4` (about 0.0010472 rad per coordinate), clamps them using the limit at `0x720c8c` (π/4), and rejoins the original orientation submission.
- `CONFIRMED` static: mode-3 setup calls `0x4f2740` from `0x4f3159`. It supplies the normalized rectangle `{0.35, 0, 0.30, 1.0}` to the camera viewport setter, with the top at 0 and full height at `0x4f2781`.

## Reference regressions to retest

- `menuscale`: main-menu and pause hit tests, clipped map legend and selection, zoomed loading screens, missing early scaling, and the stock weapon/inventory view. Validate briefing photos opened from a mission separately.
- Rendering: fixed aspect in offscreen and postfilter passes, in-game map alignment, Esc handling, high-DPI cursor position, and window placement across multiple monitors.
- Timing: high-FPS animation and cutscene sync, saved-game and new-game loading. The reference had intermittent load crashes both with and without its proxy. Its notes list suspected causes and leave attribution open.
- Compatibility: the reference observed Windows `apphelp.dll` interposing a caller. A future Contracts call-site gate should resolve the original caller or fail closed. Additional distributions and renderer wrappers require independent checks.

[Reference known issues](https://github.com/VictorG238/Hitman2Enhanced/blob/d475810/docs/KNOWN_ISSUES.md)
