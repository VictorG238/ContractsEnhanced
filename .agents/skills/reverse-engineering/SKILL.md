---
name: reverse-engineering
description: "Coordinate Hitman: Contracts Glacier research from a precise question to reproducible evidence. Use when finding the function, structure, global, renderer or configuration path behind a behavior, or comparing a Hitman 2 Enhanced fix with its possible Contracts equivalent."
---

# Reverse engineering workflow

1. Read `docs/INDEX.md` and the relevant section of `docs/FUNCTION_REGISTRY.md` or `docs/FIXES.md`. Search for prior work on the exact address, symbol, string or behavior.
2. Define the question, identify the target and hash the selected file. Check `docs/EXECUTABLE_ANALYSIS.md`; treat all addresses and layout assumptions from a different hash as unverified.
3. Find a narrow evidence source. Prefer existing hash-matched findings, REA/Ghidra xrefs or a focused decompilation, then the project tools and LLVM listed in `docs/AGENT_TOOLING.md`. Load the host `reverse-engineer-anything` skill before the first `mcp__rea__*` call: it routes the target to the right REA tool, works summary-first, cites Evidence IDs and closes the session.
4. For an equivalent feature, trace the native input, condition and state change in each game. Verify what the Contracts build does before proposing adaptation. Shared class names or API imports are candidate evidence.
5. Validate addresses, object layout, calling convention and behavior separately. Choose an isolated runtime test when static analysis cannot show the observable effect.
6. Record findings and remaining questions with `research-documentation`.

| Question | Skill |
|---|---|
| Any REA MCP call: open a target, decompile, trace references or observe a runtime | host `reverse-engineer-anything`, then the matching skill below |
| File layout, imports, exports or hashes | `binary-analysis` |
| Functions, xrefs, vtables or ABI | `ghidra-analysis` |
| Loaded modules, engine state or frame pacing | `runtime-debugging` |
| Display mode, camera and interface | `graphics-research` |

Keep inspection read-only, capture only the evidence each question needs and report tool failures that limit conclusions.
