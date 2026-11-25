# EXP-002 · Camera aspects and the graphics menu

**Date:** 2026-11-25

**Status:** Static paths and gameplay and main-menu perspective baselines confirmed. HUD behavior and menu scaling require runtime verification.

The goal was to distinguish authored camera aspects, the graphics menu, and the gameplay FOV path before considering a Hor+ fix. Evidence comes from `HitmanContracts.exe` Steam 1.0.0.175, build 172034, SHA-256 `189f8ce2e40603db1387266e960fcf102c479ad4de83d31b1cbfe3647b6cd702`. Code and data locations are preferred virtual addresses at image base `0x400000`. Additional menu text observations are from the read-only `MainMenu.ZIP` and `InventoryMenu.ZIP` copies, SHA-256 `14db1cdb34fa1d450d17e9f1707ea10438bb9494f7ffac28a336f5c0e7177a90` and `488a48353d804b6f2c55faf0291c2236973efefc3acc6cfca9cc05618acaa911`.

## Authored camera framing

- `CONFIRMED` The class registration at `0x436a90` associates the name `ZCAMERA` with class info `0x794614` and factory `0x438540`. The factory calls the constructor at `0x436ae0`, whose write `c7 06 08 26 71 00` at `0x436b24` installs vtable `0x712608`.
- `CONFIRMED` The camera schema at `0x75ba40` has `Aspect={NORMAL,WIDESCREEN,PANAVISION,FORCE43}` and a default normalized viewport `winpos[4]={0,0,1,1}`. The scene initializer `0x436ce0` occupies vtable slot `+0x114`. It compares modes 1, 2 and 3 at `0x436e11`, `0x436e8f` and `0x436f29`.
- `CONFIRMED` Mode 1 chooses a vertical inset of 0.125 or 0.01 in the traced branch. In fullscreen it scales the inset by `(4/3)/(width/height)` using `[sys+0x71]` and `[sys+0x75]` at `0x436e4a..0x436e56`. Windowed mode retains the default inset.
- `CONFIRMED` The flag literal `WideScreen` at `0x75bbb0` has exactly two absolute references in the scanned image, in the mode-2 and mode-3 branches. The virtual calls at `0x436ed8` and `0x436f72` reach `g_pGlobalCom` slot `+0x90` in both branches. This object is assigned at `0x41b717`, with vtable `0x72ceec` installed at `0x6135e0`. Its boolean read function `0x612790` delegates to typed key lookup `0x612940` and normalizes the result.
- `CONFIRMED` Mode 2 selects vertical inset 0.122 or 0.216. Mode 3 selects horizontal inset 0.125 or zero. Both submit the normalized rectangle through camera slot `+0x154` to `0x437860`, which copies four floats into `[camera+0x16c..0x178]` and caches height divided by width at `+0x17c`.
- `OPEN` A producer for the `WideScreen` GlobalCom key has not been established. A literal search is bounded to this executable and does not exclude producers from scripts, scene resources, or indirect key construction.

## FOV and camera transfer

- `CONFIRMED` Scene initialization converts the authored angle from degrees and stores radians at `[camera+0x58]` (`0x436d79..0x436d88`). The base constructor writes 70°. The camera angle setter `0x437210`, vtable slot `+0x13c`, also accepts degrees and uses the same radians conversion constant at `0x7127c0`.
- `CONFIRMED` Method `0x4380e0` stores a bool at `[camera+0x18c]` and chooses fixed angles of 67° or 81°. The constructor initializes the bool to zero and serialization reads it at `0x4382e4`. The executable contains five pointers to the method, all at slot `+0x1a8` of the base and derived camera vtables. No direct x86 call was found, and the simple `call/jmp [reg+0x1a8]` scan found no caller with a verified camera receiver and one stack argument. The method's runtime use and trigger remain `OPEN`.
- `CONFIRMED` In the `ZCAMERA_MainCameraControl` update path, `0x4c19ad` sets the destination viewport through slot `+0x154`. At `0x4c19e0..0x4c19f2` it loads the source camera angle from `[ebp+0x58]`, converts to degrees and passes it to the destination camera's FOV setter. Its destination camera is `[controller+0x4]`. The controller class-info identity is `0x799098`.
- `CONFIRMED` The render path at `0x6c0110` computes viewport width and height from edges, and `0x6c0172` calls camera slot `+0x184`, which resolves to `0x4378f0` for the base camera table. The six stack arguments include the incoming angle at `[camera+0x58]`, two camera range fields, viewport width and height, and a renderer-provided scalar. The callee computes camera factors and updates six frustum planes. Callsite bytes are `ff 93 84 01 00 00`; the callee ends at `0x437dce` with `ret 0x18`.

## Graphics and Adjust Screen menus

- `CONFIRMED` Graphics menu class info is `0x79b000`, factory `0x574210`, and vtable `0x727850`. The option change and reset paths `0x571700` and `0x572610` reference native configuration names including `Resolution`, `DrawDistance`, `GammaValue` and `PostFilterLOD`.
- `CONFIRMED` Both graphics handlers send `UpdateConfiguration` to `MainCamera` when applying draw distance. The controller registers that message ID at `0x4c1146`. Its dispatch at `0x4c1314..0x4c133c` reads `DrawDistance` into `[controller+0x51]`, later multiplying the source camera's far clip by that value at `0x4c1a0d`. This traced message branch leaves the FOV unchanged.
- `CONFIRMED` Adjust Screen class info is `0x79aed4`, factory `0x5742d0`, and vtable `0x727b30`. Its `+0x114` callback `0x574c00` computes half the configured width and height minus existing X/Y offsets before calling a position method. The menu assets' `AdjustScreenMessage` describes using the right analog stick to adjust screen position.
- `CONFIRMED` No `WideScreen`, `wide screen`, `Panavision` or `FORCE43` substring was found in ASCII or UTF-16 scans of GMS, PRM, LOC, or SUP members of the two sampled menu ZIPs. This is a literal search over these members, with no claim about compressed inner data or other scenes.

## Direct3D 8 perspective baseline

The isolated game copy used the hash above and the local diagnostic proxy. The full viewport for the first mission produced the same symmetrical perspective matrix at both accepted fullscreen modes. [Runtime procedure](../../RESEARCH_LOG.md#exp-001--native-presentation-and-clock-baseline)

| Requested mode | Observation |
|---|---|
| 800 × 600 fullscreen | First mission `m11=1.499437`, `m22=1.999249`. |
| 1920 × 1080 fullscreen | First mission `m11=1.499437`, `m22=1.999249`. |
| 1920 × 810 windowed | The device accepted the request. No active mission projection capture. |
| 2560 × 1080 fullscreen | Native D3D8 device creation returned `0x8876086c` on the test adapter. |

`CONFIRMED` `m22/m11` remains 4:3 at the two measured fullscreen sizes. The matrix implies 67.40° horizontal and 53.15° vertical FOV. `INFERRED` Mapping that uncorrected matrix onto the wider full viewport stretches pixel-space geometry. A 16:9 Hor+ reference would have `m11≈1.124578`, unchanged `m22`, and horizontal FOV ≈83.29°.

## Main-menu render and pointer paths

- `CONFIRMED` runtime. An isolated 1280×720 window with `DefaultScene=MainMenu.gms` displayed the stock labels, animated background, cursor and logo. The two logged projections came from the shared `0x5e67c6` return site. The initial projection had `m11=1`, `m22=1`, `m33=1.052632`, `m43=-0.526316`. The stable menu had `m11=2.414214`, `m22=3.007335`, `m33=1`, `m43=-5`. The corresponding run starting in `AllLevels\Logos.gms` had `m11=1.428148` and `m22=1.779014` while a logo was visibly still on screen. The 45° observation belongs to the main menu and the 70° observation belongs to the logo scene under those start conditions.
- `CONFIRMED` static. The `InsideMainMenu` key at `0x76b298` is set at `0x56f210` and cleared at `0x56f252` and `0x565eb0`. The typed check at `0x56e0a7` uses the GlobalCom object at `[sys+0xa5]+0x2c59` and vtable slot `+0x90`, which resolves to `0x612790` in the observed GlobalCom tables.
- `CONFIRMED` static. `ZWINDOWS` installs vtable `0x71cc18`. Slot `+0x1f8` at `0x4b7820` derives mouse movement from `[sys+0x7f1/+0x7f5]`, subtracts the previous raw position, applies the sensitivity at `[windows+0x7c]`, and adds the delta to the current UI position. The call at `0x4b78c9` dispatches the new position through slot `+0x1f0` (`0x71ce08`, target `0x4b7980`). That setter clamps to the configured dimensions, writes `[windows+0x5c/+0x60]`, positions the cursor geometry and runs native hit-testing. The separate `0x4b7920` path reaches the same setter with an absolute position.
- `CONFIRMED` by tester screenshots from 0.2.0. The 45° projection experiment enlarged the options and cropped the animated background, changing 47's framing. The release retired the projection and cursor changes in 0.2.1. `OPEN`: isolating UI-only scaling and matching hit tests without changing the scene camera.

Reproduce the baseline by starting separate copies with `DefaultScene=MainMenu.gms` and `DefaultScene=AllLevels\Logos.gms` in `HitmanContracts.ini`. Keep `Window` present, request `Resolution 1280x720`, and set `[log] Level=2` in the proxy INI. Capture the visible client while the corresponding projection is logged. Inspect `0x56f1f3..0x56f255`, `0x56e080..0x56e0ad`, `0x4b7820..0x4b796f`, and `0x4b7980..0x4b7cc8` to reproduce the state and pointer trace.

## Reproduction

From a hash-matching snapshot, inspect the PE export data with `python -I tools/pe_inspect.py <path>` and use LLVM for bounded slices. Useful ranges are `0x436ce0..0x436fbb` (authored viewport), `0x437860..0x437dd1` (viewport setter and frustum), `0x4380e0..0x438102` (67°/81° setter), `0x4c19ad..0x4c1a17` (game camera transfer), `0x6c0110..0x6c0178` (render call), and `0x574c00..0x574c81` (screen-position calculation).

```powershell
llvm-objdump -d --x86-asm-syntax=intel --print-imm-hex --start-address=0x436ce0 --stop-address=0x436fbb HitmanContracts.exe
llvm-strings -t x HitmanContracts.exe | Select-String 'Aspect=|WideScreen|AdjustScreen'
```

For the key and setter references, search the corresponding little-endian VA bytes in the image, then confirm each match lies in a decoded instruction operand or a vtable. Use Python's `zipfile` to read menu members without extracting them. Raw executables and archives stay in local samples.

## Implications

`CONFIRMED` The render packet builder at `0x623a50` copies the camera angle to `[packet+0x104]` and reads its aspect via slot `+0x160` into `[packet+0x124]`. The perspective builder `0x5e64c0` consumes both values. The culling frustum at `0x4378f0` receives the same camera angle through the render call above and reads the camera aspect at `+0x17c`. This connects the camera state with separate projection and visibility consumers. [Renderer evidence](../../FIXES.md#aspect-evidence)

`HYPOTHESIS` Applying the Hor+ angle and compensated aspect together to the controller's destination camera could update both the perspective and culling frustum while keeping the change local to that camera. `OPEN` Determine which passes consume that destination camera during mission gameplay, scoped view, scripted cuts, inventory, map and HUD. Measure the rendered projection, culling at the edges, and UI positions at matched states before selecting a correction.
