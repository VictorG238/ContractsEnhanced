# Agent tooling

[AGENTS.md](../AGENTS.md) is the shared operating guide. Codex and other agents can read the matching skill in `.agents/skills/`. `CLAUDE.md` imports the guide and Claude Code discovers the equivalent descriptions in `.claude/skills/`.

| Work | Skill |
|---|---|
| Locate the parser, engine loop or data flow behind a behavior | `reverse-engineering` |
| Identify a build, inspect PE headers, imports or exports | `binary-analysis` |
| Follow a string reference, vtable call or function | `ghidra-analysis` |
| Measure frame cadence, inspect loaded modules or watch a value | `runtime-debugging` |
| Compare presentation parameters, camera projection or HUD | `graphics-research` |
| Record an address, experiment, conclusion or open issue | `research-documentation` |

Look up the target build and any existing findings before opening a binary analysis session. [Knowledge index](INDEX.md) · [Binary identity](EXECUTABLE_ANALYSIS.md#binary-identity) · [Function registry](FUNCTION_REGISTRY.md)

1. Existing evidence for the exact file hash.
2. Connected REA with Ghidra for focused static analysis. Load the host `reverse-engineer-anything` skill first; it selects the REA tool for the target and keeps results summary-first with Evidence IDs. Open an absolute path to the target, then use relevant string, reference, function or byte queries. Close the native session with `close_binary` when done.
3. Repository tools for PE inspection, snapshots, process observation and graphics logs. Follow the help for installed script options.
4. LLVM tools for a bounded disassembly or independent PE check.
5. A new reusable tool when these options cannot answer a specific question.

REA string queries are limited to objects defined by the provider. Decompiled types and names may be inferred. Bookmarks and evidence IDs depend on the session, so record hash, addresses and supporting observations in project docs. For missing tools or provider failures, follow that skill's connection and recovery guide, report the limitation and continue with the next option above.

Use `python -m unittest discover -s tests -p test_agent_skills.py` for structural checks of both skill trees. Runtime skill selection depends on the host and the request.
