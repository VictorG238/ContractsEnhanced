---
name: binary-analysis
description: "Inspect the Windows PE files of Hitman: Contracts. Use when checking PE headers, sections, imports, exports, version resources, binary identity or strings, or converting between virtual addresses, RVAs and file positions. Uses the project PE inspector, REA and LLVM without writing the input."
---

# PE binary analysis

1. Find the executable build in `docs/EXECUTABLE_ANALYSIS.md` and confirm the full SHA-256 of the file being inspected. Use an isolated snapshot under `samples/local/`.
2. Run `python -I tools/pe_inspect.py --summary <file>` or request `--json` for programmatic fields. Check exact options with `--help`.
3. Corroborate layout, imports or exports with `llvm-readobj`. For REA queries such as `inspect_pe_resources` or `open_binary`, load the host `reverse-engineer-anything` skill first. For instructions or cross-references, use the `ghidra-analysis` skill.
4. Read the section table before mapping an RVA. File data can only back the raw portion of the section. Account for the actual module base during runtime comparisons.

| Location | Meaning |
|---|---|
| VA | Preferred image base plus RVA for a static analysis view |
| RVA | Offset within the loaded module |
| Runtime VA | Observed loaded base plus RVA |
| File offset | Raw section pointer plus the offset from its section RVA, when file-backed |

Verify PE imports separately from runtime-loaded modules. A name in the import table establishes availability, and a traced call or runtime log establishes use. A timestamp or version string cannot uniquely identify an executable build. Record hash, tool, address type and evidence with the `research-documentation` skill.
