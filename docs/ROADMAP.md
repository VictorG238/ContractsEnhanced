# Research and development roadmap

The first supported research target is the local Steam executable identified in [Executable analysis](EXECUTABLE_ANALYSIS.md). Track individual fixes in [Fix catalog](FIXES.md), address and byte evidence in [Function registry](FUNCTION_REGISTRY.md), and completed runs in [Research log](RESEARCH_LOG.md).

## 1. Bootstrap and presentation pacing

- The independent Win32 C++17 project retains the reference's fix registry, config/logging split, static CRT, isolated test workflow, MIT license, and ZIP packaging.
- Direct3D 8 forwarding and pacing passed isolated mission runs at fixed 15, 60 and 144 FPS and automatic 144 FPS. See the [Fix catalog](FIXES.md) for mode tests and the adapter's fullscreen ultrawide error.
- Validate a complete 4:3, 16:9 and ultrawide mode matrix, testing fullscreen and windowed where the adapter exposes them. Include the original game and the proxy with all fixes disabled. The native configured-size path already forwards the requested dimensions.

## 2. Clock and simulation

- The truncating clock is confirmed in static analysis and uncapped runtime. The experimental timer passed the clock comparison at 60, 144 and uncapped in the first mission, and passed the isolated harness at 30, 60, 144 and 3000 FPS. Compare the remaining mission transitions and repeat with both fixes independently disabled.
- Maintain coverage for exact original bytes, executable hash, rel32 operand alignment, x86 register and x87 stack behavior, exceptional inputs, resets and module lifetime.
- Use repeatable timed actions and cutscenes to identify which systems consume the integer clock or separately convert per-frame deltas. Reproduce visible movement, physics, animation and input issues before modifying those sites.

## 3. Camera, HUD, menus and settings

- Trace the camera/UI ownership before changing the fixed-aspect projection identified at 1080p. The main-camera controller's owned camera is a candidate because the native renderer and frustum setup consume its FOV and aspect. Verify its identity in gameplay, scoped view, map, inventory, cutscenes and offscreen passes. Keep the vanilla framing at 4:3 and verify any corrected wider view separately from UI scale. [Camera experiment](experiments/EXP-002_camera_aspect/README.md)
- Trace active menus and input from real transitions. Native main-menu centering and map coordinate conversions are separate, so measure them independently. Test main menu, options, briefing, pause, inventory, map, subtitles and load screens with mouse and keyboard. Check click targets and pointer limits at every scale.
- Inspect TEX/PRM/ZGF format and game-local font sources only if the UI scale makes the original text visibly soft.
- Expose verified options through the project INI. Investigate an in-game page after rendering and input behavior are understood.

## 4. Contracts-specific behavior and distribution

- Fix the D3D renderer's visual defects (window rain, smoke, river, indoor rain, menu lighting, fence culling) in the order and with the evidence kept in [Visual defects](VISUAL_DEFECTS.md).

- Survey local error records and runtime behavior for reproducible Contracts defects. Record the original mode, active wrapper and game state. Compare any ReShade/OpenGL observations with an isolated baseline before attributing them to Glacier.
- Check in-game keyhole steering, mask alignment and collision using the native mouse fallback identified statically. Investigate mission-specific collision or statistics behavior when there is a Contracts reproduction.
- Check new Steam, retail, or GOG binaries by SHA-256 before adding engine-address features. Confirm their presentation path and keep unsupported profiles visible in the log.

## Reference components and reuse

| Hitman 2 Enhanced component | Contracts handling |
|---|---|
| `src/common/d3d8_min.h`, `src/proxy/`, `src/fixes/fix.h`, `registry.cpp` | Reuse the Win32 D3D8 API boundary and registry design. Contracts uses embedded renderer factories, so engine-caller classification needs its own evidence. |
| `src/common/sha256.*`, `code_patch.*`, `src/fixes/exe_redirect.*`, `game_build.*` | Keep the hash, expected bytes, page and ABI checks as design reference for an engine fix; derive build profiles and patch sites from Contracts. |
| `src/fixes/zwindows.*` | The reference's window probe explains its menuscale decisions. Contracts exports related class information, while its object layout, lifetime and UI state still need verification. |
| `tools/pe_inspect.py`, `snapshot_game.py`, `runtime_dump.py`, `watch_values.py` | Adapt the standard-library PE, hashing and read-only runtime workflows. Gate absolute addresses on a Contracts binary and observed load base. |
| `tools/analyze_d3d8_log.py`, `d3d8_logger_install.py`, `package_release.py` | Reuse ZIP packaging and the normal configuration workflow. The old parser and installer target the reference's log, file inventory and rollback manifest. Adapt them only when the Contracts formats and deployment path require it. |
| `tools/iat_annotate.py` | The observed Contracts build has a readable on-disk import table. Reuse annotation methodology if a supported build needs it. |
| `tools/hdfonts_build.py`, `hidden_valley_map.py` | Retain as reference for font/container methods and mission research respectively. Game data and identifiers require independent Contracts evidence. |
| `tests/native/`, `tests/test_*.py`, `.github/workflows/build.yml` | Preserve the split between deterministic logic, native proxy smoke tests, and game validation. Adapt tests to the implemented APIs and run native builds on Windows. |
| `installer/`, `LICENSE`, `CONTRIBUTING.md`, agent skills | Reuse the MIT notice and development/evidence conventions. Publish the ZIP first. Installer artwork, translations and the installer-specific font builder depend on the old project's release scope. |

[Reference architecture](https://github.com/VictorG238/Hitman2Enhanced/blob/d475810/docs/ARCHITECTURE.md) · [Reference decisions](https://github.com/VictorG238/Hitman2Enhanced/blob/d475810/docs/DECISIONS.md)
