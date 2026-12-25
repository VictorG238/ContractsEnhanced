# Knowledge index

| Document | Contents |
|---|---|
| [Executable analysis](EXECUTABLE_ANALYSIS.md) | Steam build identity and static or live engine evidence. |
| [Function registry](FUNCTION_REGISTRY.md) | Hash-bound addresses and change boundaries. |
| [Fix catalog](FIXES.md) | Reference fixes, Contracts applicability, and verification state. |
| [Architecture](ARCHITECTURE.md) | Proxy, fixes, and separation of static and runtime checks. |
| [Installation](INSTALL.md) | Player setup and INI keys. |
| [Research log](RESEARCH_LOG.md) | Chronology and reproducible runtime experiments. |
| [Known issues](KNOWN_ISSUES.md) | Platform limits and cases that still need evidence. |
| [Roadmap](ROADMAP.md) | Remaining engine comparisons and validation. |
| [Visual defects](VISUAL_DEFECTS.md) | Rendering defects of the PC version (D3D against OpenGL and consoles), their evidence and the order of work. |
| [Agent tooling](AGENT_TOOLING.md) | Skill selection and research tool order. |

`CONFIRMED` records direct evidence. `INFERRED` records conclusions derived from observed facts. `HYPOTHESIS` records an untested explanation. `OPEN` records missing evidence or a pending decision. Static and runtime confirmations have separate scope.

| Experiment | Evidence |
|---|---|
| [EXP-001](RESEARCH_LOG.md#exp-001--native-presentation-and-clock-baseline) | Native presentation and clock baseline, fixed and monitor-selected caps. |
| [EXP-002](experiments/EXP-002_camera_aspect/README.md) | Camera aspect calculation, native menus and available hook boundaries. |
| [EXP-003](RESEARCH_LOG.md#exp-003--fractional-clock-accumulation) | Win32 harness, live clock comparisons and an ultrawide windowed check. |
| [EXP-005](RESEARCH_LOG.md#exp-005--main-menu-post-filter-vd-01) | Main-menu frame capture, D3D against OpenGL, and the post filter behind VD-01. |
| [EXP-006](RESEARCH_LOG.md#exp-006--mission-captures-of-the-video-scenes-vd-02-to-vd-08) | Owner's F11 captures of the video scenes: scene identification, the weather draws and the leaked texture transform. |
| [EXP-007](RESEARCH_LOG.md#exp-007--fence-culling-vd-08) | The one-sided fence of VD-08, the engine's "twosided" flag, and how to replay the owner's captured views. |
| [EXP-008](RESEARCH_LOG.md#exp-008--main-menu-light-and-rain-vd-01) | The main menu's beam, colour tables and still rain, and why textures do not scroll in Direct3D. |
| [EXP-009](RESEARCH_LOG.md#exp-009--slaughterhouse-smoke-and-blue-room-vd-02-vd-03) | The slaughterhouse's grey smoke, the colour tables of every mission, and the halo of the blue tubes. |
| [EXP-010](RESEARCH_LOG.md#exp-010--stepped-light-beam-in-the-club-vd-09) | The club's stepped light beam, and how `DisableDXT` reduces every compressed texture to 16 bits. |
| [EXP-011](RESEARCH_LOG.md#exp-011--widescreen-view-and-its-edges) | The cramped widescreen view, and a turn-on-the-spot test for scenery missing at the screen edges. |
| [EXP-012](RESEARCH_LOG.md#exp-012--red-shop-windows-and-river-splashes-vd-06-vd-04) | The still rain on the red shop windows, and the rain splashes that cover the river in dots. |
| [EXP-013](RESEARCH_LOG.md#exp-013--rain-inside-the-restaurant-vd-07) | The rain inside the restaurant, and the two rain routines, of which one ignores the clip planes. |
| [EXP-014](RESEARCH_LOG.md#exp-014--shadows-darkened-twice-and-the-enforcers-scope-vd-10-vd-11) | Shadows applied once per layer of ground, the one scope part that the world can hide, and the speed of the rain on the main menu's floor. |

| Tool | Purpose |
|---|---|
| `tools/pe_inspect.py` | Read-only PE structure, imports, exports, and version survey. |
| `tools/snapshot_game.py` | Hash-checked working copy of top-level binaries and configs. |
| `tools/runtime_dump.py` | Read-only module inventory and memory capture inside `samples/local/`. |
| `tools/watch_values.py` | Read-only pointer-chain polling and wall-clock statistics. |
| `tools/package_release.py` | Validate and build the Win32 release ZIP and optional Inno Setup installer; `--notes` writes the release notes of the current version from `CHANGELOG.md`. |
| `installer/ContractsEnhanced.iss` | Inno Setup 6 installer: 14 languages (`installer/lang/*.iss`, `installer/info-*.txt`; Chinese and Hindi message files in `installer/languages/`), artwork from `installer/make_art.ps1`. |
| `.github/workflows/build.yml` | CI build and tests on every push; a `vX.Y.Z` tag publishes the zip, the installer and `SHA256SUMS.txt` as a GitHub release. |
