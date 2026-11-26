---
name: runtime-debugging
description: "Observe a running Hitman: Contracts process and compare engine and presentation state with static evidence. Use when listing loaded modules, watching a pointer chain, studying game clock or frame timing, or using the project's D3D8 proxy to verify a fix in an isolated copy."
---

# Runtime observation

1. Verify the target from `docs/EXECUTABLE_ANALYSIS.md`. Follow `AGENTS.md` and `docs/INSTALL.md` to prepare an isolated test directory under `samples/local/`. Use the game's supported launch path when required by the build.
2. Keep passive tools read-only. Use `python -I tools/runtime_dump.py --help` for process capture and `python -I tools/watch_values.py --help` for repeatable value sampling. Confirm the PID and image path when multiple installations or copies are present. For REA runtime tools such as native call observation or process captures, load the host `reverse-engineer-anything` skill first and stay within the target and lifecycle each request declares.
3. Verify module bases from the run before resolving any runtime address. Record module plus RVA in durable notes, along with the observed base when useful for reproduction.
4. For a proxy test compare equivalent runs with the feature disabled and enabled. Record process and build, scene, device settings, time, sample count and any existing overlays or graphics wrappers.
5. Keep full captures and logs under `samples/local/`. Preserve the live installation. Report an unsupported probe or failed launch as such and save a reproducible excerpt with `research-documentation`.

Frame presentation, wall time and simulation time are different observations. Compare clock progression and gameplay at controlled frame rates before asserting that a cap fixes animation, physics or input. For instance-bound values, repeat after scene transitions and pauses to check object lifetime and resets.
