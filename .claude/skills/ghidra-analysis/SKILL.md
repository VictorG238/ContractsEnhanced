---
name: ghidra-analysis
description: "Targeted decompilation and disassembly of Hitman: Contracts with the REA Ghidra provider and LLVM. Use when locating cross-references, inspecting one function or vtable, reconstructing control or data flow, checking an instruction sequence, or naming a range using evidence."
---

# Ghidra analysis with REA

1. Check `docs/FUNCTION_REGISTRY.md` for a result tied to the same executable hash.
2. Load the host `reverse-engineer-anything` skill and follow its routing, summary-first and recovery guidance. Discover the available REA schemas, then open the selected snapshot using `open_binary` with an absolute path and the Ghidra provider. Check the SHA-256 returned for the bound target.
3. Start with `search_strings` on the exact key or error message, then inspect `xrefs` for candidate callers. Provider-defined strings cover only part of the file.
4. Use `procedure_pseudo_code` or `analyze_function` for one function. Compare with `procedure_assembly` or `read_bytes` when stack layout, caller identity or an instruction boundary matters.
5. Where the provider cannot recover a function, disassemble only the relevant range with `llvm-objdump -d -M intel --start-address=<VA> --stop-address=<VA> <image>`. Record how the entry and return were identified.
6. Persist the file identity, evidence ID, supporting instructions or references and any provisional names. Close the native session with `close_binary` at the end.

For a class or vtable, start from its exported `ClassInfo`, follow the registration to the factory and then the constructor that stores the vtable. `ZHM2CameraClass` (`docs/FIXES.md`, Camera field of view) is a worked example.

Treat inferred function names, types and class fields as provisional. A vtable target may require checking the original table entry and the dispatch instructions. Confirm runtime claims with a runtime observation. If REA tools are missing or a provider fails, follow the `reverse-engineer-anything` recovery guide, report the limitation and fall back as described in `docs/AGENT_TOOLING.md`.
