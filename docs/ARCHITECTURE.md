# Architecture

The reference implementation at Hitman 2 Enhanced `d475810` uses a Win32 C++17 DLL, a registry of callback-based fixes, per-fix INI sections, and Python release and research tooling. Contracts keeps these boundaries. Contracts' renderer lives in `HitmanContracts.exe`, so the host starts from its Direct3D 8 import and the runtime's public COM methods.

- `src/proxy/` exports `Direct3DCreate8` and forwards to the Windows system DLL. It initializes on the first call outside the loader lock. Vtable slots are intercepted only for the configured fixes or logging level. Beyond setup, detailed projection sampling is limited to diagnostic mode.
- `src/common/` records the public D3D8 ABI subset and shared low-level functionality needed by enabled fixes.
- `src/fixes/` registers locally owned feature code. The frame pacer runs after successful `Present` calls, resets its scheduling origin after a missed period, and uses QPC and a high-resolution waitable timer where available. The timer fix targets a single verified conversion site in the game clock update.
- `tools/` contains standard-library research scripts and a release packager. `samples/local/` holds untracked game copies and experimental data. `tests/` separates synthetic and native checks from local in-game experiments.

With both fixes disabled and log level `0`, `Direct3DCreate8` uses the system implementation without installing D3D8 method hooks. At level `1`, setup logs record the requested and returned presentation parameters. Level `2` adds successful presentation cadence and distinct projection observations. Each renderer setup has room for 24 full-viewport and eight other observations. Projections record the immediate caller, last observed viewport and two matrix scales. They can mix game cameras, menus and shared render passes.
