# Changelog

## 0.3.0

- Turn on the game clock fix (`timer`) by default in the shipped INI and the installer. Without it, game time runs slower above 60 FPS: 0.9375 game seconds per second at 240 FPS, 0.703 at 360, and nearly stopped above 1024. With it, the engine clocks hold real time from 60 to about 1500 FPS.
- Add resolution, display mode and field of view to the F10 panel, with a help line for the selected row. Resolution and display mode are written to `HitmanContracts.ini` and apply after a restart. The original lines are kept in `[original]` of `contracts-enhanced.ini`.
- Add the experimental `aspect` fix, off by default. It draws the gameplay camera in the screen's proportions instead of stretching the 4:3 lens, keeping the horizontal angle. The correction is made in the engine's camera packet, so the skinned character and the weapons it holds stay together; an earlier D3D-only version left weapons floating beside the hands. The installer offers it unchecked. The development `[horplus]` setting is no longer read.
- Both apply only to the 70-degree gameplay camera, so the main menu and its 3D logo keep their framing.
- The field of view changes the gameplay camera inside the engine, live, from 70% to 140%. The patch sets the ZHM2CameraClass angle in each camera packet, so drawing and culling widen together. Menus, the logo and other cameras keep their angle. Part of the HUD moves with wider values.
- The frame limiter defaults to the monitor refresh rate in a new configuration.
- Paint the F10 panel at screen resolution so text stays sharp, and restyle it after the Hitman: Contracts menus: moonlit slate-blue surfaces, silver rules, small-caps labels and a serif title with CONTRACTS in the logo's red.
- Resolve the renderer caller through Windows compatibility shims before the timer checks its call site. A shimmed launch previously left the timer inactive.
- Log the first process exceptions with their module offsets in `contracts-enhanced.log` to diagnose load crashes.

## 0.2.1

- Restore stock main-menu framing by retiring the experimental projection and cursor hooks, including on upgrades with menu scaling enabled in the INI.
- Restyle the F10 panel with cool blue-gray surfaces, a steel-blue selection and cool white text.

## 0.2.0

- Add an in-game F10 panel for FPS settings, with live changes and persistence.
- Add monitor refresh, 30–360 FPS presets, and unlimited to the panel.
- Include the panel option in the Windows installer.
- Add an opt-in main-menu scaling experiment for the known Steam executable. Visual framing and mouse alignment still need a live check.

## 0.1.0

- Initial Win32 Direct3D 8 proxy, fix registry, INI, and release ZIP.
- Add opt-in fixed and monitor-based frame pacing.
- Add an experimental fractional game clock accumulator for the verified Steam build.
- Record native custom resolution behavior, projection and frame cadence, and the porting inventory from Hitman 2 Enhanced.
- Include isolated build checks and local read-only analysis tools.
