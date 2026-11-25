---
name: graphics-research
description: "Investigate the graphics pipeline in Hitman: Contracts. Use when tracing resolution handling, fullscreen and windowed behavior, widescreen and ultrawide aspect, camera projection and field of view, HUD, menus, input coordinates, viewport state, refresh or VSync."
---

# Glacier graphics research

1. Read the graphics status in `docs/INDEX.md`, `docs/FIXES.md` and `docs/KNOWN_ISSUES.md`. Reuse only findings for a matching binary and graphics path.
2. Define the quantity under investigation. For resolution, distinguish the configured size, requested device dimensions, actual back buffer, monitor mode and viewport. Verify which renderer is used by the observed scenario.
3. Trace config input or graphics call sites with `ghidra-analysis`. Collect supported device and frame observations from an isolated game copy.
4. Compare 4:3, 16:9 and ultrawide at matched vertical resolutions where possible. Record the display mode and distinguish projection changes from stretching, cropping and letterboxing.
5. Identify gameplay, cutscene, offscreen and UI passes before changing projection or placement. For changed menus, exercise cursor positioning, selection and navigation as well as visual scale. Check inventory, map, briefing and loading paths independently.

For a centered perspective projection, use `fovX = 2*atan(1/m11)` and `fovY = 2*atan(1/m22)` after confirming the matrix convention. Off-center or orthographic matrices need their own treatment. A projection model from Hitman 2 is a search lead for the Contracts camera and UI paths. Keep presentation measurements and changes to simulation timing distinct.
