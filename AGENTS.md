# AGENTS.md — Contracts Enhanced

Start with [the knowledge index](docs/INDEX.md). Read the relevant topic and the latest entries in [research history](docs/RESEARCH_LOG.md) and [known issues](docs/KNOWN_ISSUES.md) before changing behavior.

## Evidence and game files

- Tag technical findings `CONFIRMED` (reproducible observation), `INFERRED` (reasoned from evidence), `HYPOTHESIS` (untested), or `OPEN` (unresolved). Distinguish static evidence, isolated tests and game observations.
- Record locations in [the function registry](docs/FUNCTION_REGISTRY.md) with their address type, full binary SHA-256 and enough evidence to reproduce the finding. REA evidence IDs are session-scoped, so record the supporting bytes or references too. Verify Contracts addresses, calling conventions and structures independently for each supported build.
- Read the original installation only. Use snapshots for static work and an isolated game copy under `samples/local/` for installs, configuration changes and game tests. Follow [the install instructions](docs/INSTALL.md). Preserve original executable and game data, and respect the game's normal launch and protection mechanisms.
- Keep game binaries, game-derived assets, captures, full logs and private local paths out of Git. Small derived findings such as import metadata or log excerpts can be documented.
- Gate any engine-memory patch on the exact executable hash and original bytes. Confirm the site and its runtime ABI, including lifetime, threading and failure behavior, before enabling it.

## Development

- C++17, Win32 (x86), CMake and static MSVC runtime. Keep shared code in `src/common/`, fixes in `src/fixes/` and DLL forwarding/hooks in `src/proxy/`.
- Keep each fix independently configurable in `contracts-enhanced.ini`. Record the default, validation and test coverage in [the fix catalog](docs/FIXES.md). Preserve the original behavior if the fix is disabled or its prerequisites fail.
- Use the Python standard library for tools and `python -I` when running scripts that read game data. Get approval before adding dependencies. Use editor tools to modify source and tests.
- Configure with `cmake -S . -B build -A Win32`, build with `cmake --build build --config Release --parallel 4`, and run `ctest --test-dir build -C Release --output-on-failure`. Run tool tests with `python -m unittest discover -s tests`.
- Record research in English alongside English code, comments and documentation. Update the relevant experiment or document, the research log and the index. Commit only when asked, with no AI attribution trailers.

## Agent skills

Prefer existing hash-matched evidence, then focused REA/Ghidra analysis, then the repository tools and LLVM. See [agent tooling](docs/AGENT_TOOLING.md) for scope and selection. Before using the REA MCP tools, read the host `reverse-engineer-anything` skill: it covers target routing, summary-first results, Evidence IDs, session closing and connection recovery.

| Task | Skill |
|---|---|
| Investigate an engine feature or compare Glacier builds | `.agents/skills/reverse-engineering/SKILL.md` |
| Inspect PE data, address mapping or binary identity | `.agents/skills/binary-analysis/SKILL.md` |
| Trace functions, xrefs or vtables | `.agents/skills/ghidra-analysis/SKILL.md` |
| Observe process state, timing or device activity | `.agents/skills/runtime-debugging/SKILL.md` |
| Investigate resolution, cameras, viewports or UI scaling | `.agents/skills/graphics-research/SKILL.md` |
| Record findings, experiments or architecture decisions | `.agents/skills/research-documentation/SKILL.md` |

Claude Code discovers the equivalent skills under `.claude/skills/`. Keep both sets in sync.
