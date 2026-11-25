---
name: research-documentation
description: "Maintain technical research for Contracts Enhanced. Use when recording a binary identity, engine function, vtable, signature, verified offset, experiment, implementation status, limitation or design decision. Records evidence with confidence tags and updates the existing location for each finding."
---

# Research documentation

| Finding | Location |
|---|---|
| PE facts and build identity | `docs/EXECUTABLE_ANALYSIS.md` |
| Function, global, vtable or field | `docs/FUNCTION_REGISTRY.md` |
| Port disposition, configuration and verification | `docs/FIXES.md` |
| Observed issue or unresolved hypothesis | `docs/KNOWN_ISSUES.md` |
| Experiment and its sample conditions | `docs/experiments/EXP-NNN_<name>/README.md` |
| Chronology and navigation | `docs/RESEARCH_LOG.md` and `docs/INDEX.md` |

For each finding, record the scope, full binary SHA-256, address type, commands or procedure, and a small supporting observation. Include the REA evidence ID when applicable so the active session can correlate it. Write `CONFIRMED` for reproducible observations, `INFERRED` for deductions with their evidence, `HYPOTHESIS` for candidate explanations and `OPEN` for pending questions.

For game tests record the build, renderer, configuration, scenario, elapsed time or sample count and exact behavior exercised. Distinguish the scope of synthetic or device-harness tests from in-game verification. Explain corrections to existing claims and link to the document that owns each finding. Preserve the source revision when bringing in conclusions from Hitman 2. Keep game files, whole captures and machine-specific paths under the ignored local workspace.
