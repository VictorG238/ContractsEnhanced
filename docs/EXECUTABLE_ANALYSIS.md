# Executable analysis

## Binary identity

| Field | Verified installed build |
|---|---|
| Distribution | Steam app `247430`, build `172034`, from the local Steam manifest |
| Executable | `HitmanContracts.exe`, file and product version `1.0.0.175` |
| SHA-256 | `189f8ce2e40603db1387266e960fcf102c479ad4de83d31b1cbfe3647b6cd702` |
| PE | i386, PE32, `3,756,135` bytes, preferred image base `0x400000`, entry RVA `0x1fe16c` |
| Layout | `.text`, `.rdata`, `.data`, `.rsrc`; relocations stripped; COFF timestamp `2013-12-19T11:11:20Z` |

`CONFIRMED` using the Steam manifest, SHA-256, the Windows version resource, `tools/pe_inspect.py`, LLVM and REA/Ghidra. The original file was read only. On this machine the same executable starts from an isolated copy with the Steam client running. The installed `opengl32.dll` belongs to a local ReShade setup and was excluded from that test copy. The executable itself imports both `d3d8.dll` and `OPENGL32.dll`.

## Rendering

`CONFIRMED` static. The executable has `CreateD3DDll` and `CreateOGLDll` factories internally. The default `RenderD3D.dll` setting selects built-in Direct3D 8. Unlike the Hitman 2 renderer DLL, the traced Contracts paths copy both configured dimensions into the fullscreen rectangle and the D3D8 device request. `Window` is a native switch to windowed mode. The distinct built-in mode list supplies display choices. [Function registry](FUNCTION_REGISTRY.md)

`CONFIRMED` runtime. Fullscreen 800×600 and 1920×1080 requests returned exactly those device dimensions. The current adapter rejected 2560×1080 fullscreen with `0x8876086c` (`D3DERR_INVALIDCALL`). The first mission rendered in a 1280×540 window. A full-viewport perspective pass in the first mission submitted the same scales at 4:3 and at 16:9 (`m11=1.499437`, `m22=1.999249`). Their ratio is approximately 4:3 even on the 16:9 viewport. The D3D8 submission path handles multiple render passes, including shadow maps.

`CONFIRMED` static. `ZCAMERA` has authored `NORMAL`, `WIDESCREEN`, `PANAVISION`, and `FORCE43` modes. The camera reads `WideScreen` through `g_pGlobalCom` in two authored aspect branches. This evidence establishes viewport insets for those branches. Gameplay lens, culling, HUD anchors and menu hit-testing need separate validation. [Function registry](FUNCTION_REGISTRY.md)

## Timing

`CONFIRMED` static. The game samples QPC and smooths frame time. It writes floating-point seconds to `g_pSysInterface`'s object at `+0x2c` but advances the integer game clock at `+0x28` with `trunc(dt * 1024)` each update. Contracts and Hitman 2 share that conversion but have different addresses and surrounding state. The Contracts operand at VA `0x41e360` is aligned separately from the `call` opcode at `0x41e35f`. [Function registry](FUNCTION_REGISTRY.md)

`CONFIRMED` runtime. Direct3D 8 fullscreen requested presentation interval `0x1`. On the first mission baseline, successful presentations still reached roughly 974–1,148 FPS on this machine, with the main clock substantially behind wall time. The main menu after the logo stabilized near 30 FPS with the same settings. This comparison covers the observed cadence and clock, with other animation, input, AI and physics time consumers still open. [Research log](RESEARCH_LOG.md)

`CONFIRMED` runtime. The gated timer fix corrected the main clock in stable samples at 60 FPS, 144 FPS and uncapped. The original floating-point delta remains in use. [EXP-003](RESEARCH_LOG.md#exp-003--fractional-clock-accumulation)
