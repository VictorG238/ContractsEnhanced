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
| [Agent tooling](AGENT_TOOLING.md) | Skill selection and research tool order. |

`CONFIRMED` records direct evidence. `INFERRED` records conclusions derived from observed facts. `HYPOTHESIS` records an untested explanation. `OPEN` records missing evidence or a pending decision. Static and runtime confirmations have separate scope.

| Experiment | Evidence |
|---|---|
| [EXP-001](RESEARCH_LOG.md#exp-001--native-presentation-and-clock-baseline) | Native presentation and clock baseline, fixed and monitor-selected caps. |
| [EXP-002](experiments/EXP-002_camera_aspect/README.md) | Camera aspect calculation, native menus and available hook boundaries. |
| [EXP-003](RESEARCH_LOG.md#exp-003--fractional-clock-accumulation) | Win32 harness, live clock comparisons and an ultrawide windowed check. |

| Tool | Purpose |
|---|---|
| `tools/pe_inspect.py` | Read-only PE structure, imports, exports, and version survey. |
| `tools/snapshot_game.py` | Hash-checked working copy of top-level binaries and configs. |
| `tools/runtime_dump.py` | Read-only module inventory and memory capture inside `samples/local/`. |
| `tools/watch_values.py` | Read-only pointer-chain polling and wall-clock statistics. |
| `tools/package_release.py` | Validate and build the Win32 release ZIP and optional Inno Setup installer. |
