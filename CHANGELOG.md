# Changelog

## 0.5.2

- The `scroll` fix now also moves smoke that stood still in the air, such as the smoke over the lamps beside the club's dance floor and in the lounges above it (mission `C01-2`). The game calculates this movement too and loses it on the way to Direct3D.
- The `textures` fix now gives exactly the picture the game has without a `DisableDXT` line in `HitmanContracts.ini`. Until now it left colours 2 to 3% too dark and solid parts of railings and glass slightly see-through; the club in mission `C01-2` was 5% too dark. Nothing changes if the file has no such line.

## 0.5.1

- Fix the `twosided` fix doing nothing together with the `textures` fix when `HitmanContracts.ini` has a `DisableDXT` line: the far half of the fence outside the asylum (mission `C01-1`) was still missing. The installer turns both fixes on.

## 0.5.0

- Ten visual fixes, listed below. The installer turns them on together with one new option, "Visual fixes", selected by default; updating keeps the ones you switched off by hand. In the zip they are off: set `Enabled=1` in their sections of `contracts-enhanced.ini`. They have been tested in short sessions in all 13 missions, not in a complete play-through; please report anything that looks wrong.
- Fix the cramped view on screens wider than 16:9 with widescreen proportions. They now keep the height of view of 16:9 and show more at the sides: at 21:9, 100% is 84° across instead of 67°. Up to 16:9 nothing changes: 100% is still the game's normal angle, 67° in the first mission. The panel's help line now names the default.
- Add the `twosided` fix. It draws the far half of the fence around the tree outside the asylum (mission `C01-1`), which the original game leaves out. No other surface changes.
- Add the `scroll` fix. It moves the textures a level sets in motion, such as the rain on the windows of the main menu, the manor and the red-lit shop in mission `C06-2`. The game's Direct3D renderer calculates the movement but never switches it on. In the main menu, the rain's light on the floor runs at the same speed as the rain on the window.
- Add the `menulight` fix. It keeps the main menu's lamp in its warm colour, as the OpenGL renderer shows it, together with the blue beam of the lightning. Missions keep their colours.
- Add the `smoke` fix. It gives the slaughterhouse (mission `C01-2`) the blue-green smoke and walls that the OpenGL renderer shows, and keeps the glow of its lamps and blue tubes. The original turns that mission half grey. Other missions keep their colours.
- Add the `textures` fix. With a `DisableDXT` line in `HitmanContracts.ini`, even `DisableDXT 0`, the game cuts its textures to 16 or 32 levels per colour, and soft lights such as the beam over the club's dance floor break into steps. The fix keeps their full colours.
- Add the `glow` fix. Light beams and glow keep the softness they have at 640x480 instead of breaking into thin rays at higher resolutions.
- Add the `splash` fix. Rain on water shows small splashes instead of round balls, as on the river where mission `C03-1` starts. Splashes on the ground look as before.
- Add the `indoorrain` fix. It no longer rains inside rooms seen from within, such as the restaurant of mission `C08-3`. Rain outdoors looks the same, slightly thinner at the edges of the view.
- Add the `shadows` fix. A character's shadow has the same darkness all over instead of a darker patch where the ground is made of two layers, such as the cobbles where mission `C06-2` starts.
- Add the `reticle` fix. The scope of the Enforcer rifle always shows its cross. In the original anything within about 50 metres hides it. The other rifles never lost theirs.
- Add a frame capture diagnostic for rendering research (`[capture] Enabled=1`, off by default). F11 writes the next frame's draw calls, their render and texture states and the frame's textures as PNG files to `contracts-enhanced-capture\`; the log also records the device capabilities and the format checks and texture creations the renderer makes.

## 0.4.0

- New installer in 14 languages (English, Spanish, Portuguese, Brazilian Portuguese, German, French, Italian, Russian, Polish, Arabic, Japanese, Simplified and Traditional Chinese, Hindi), with a dark wizard and branded artwork at every display scale, a page that explains exactly what is installed, the game folder page shown on every run (also when updating), a link to the project page, a check for a game folder that cannot be written without administrator rights, and a warning instead of a refusal on an untested game version. Uninstalling now also removes `contracts-enhanced.ini` and `contracts-enhanced.log`, so the game folder is back to its original state.
- Releases are built and published by GitHub Actions from a version tag.
- Show an "F10 Contracts Enhanced settings" hint in the bottom-right corner of the main menu, as Hitman 2 Enhanced does on its menus, so the panel can be found. It is lettered like the menu (small capitals, no box, soft shadow), sits on the logo's baseline and scales with the screen height. It is hidden while the panel is open and throughout a mission, including its pause menu, map and inventory.
- Fix scenery missing at the screen edges with widescreen proportions or a wider field of view (seen in the rain mission). The camera's own clip planes are now widened, not only the copy in the camera packet, so every visibility pass culls with the widened view.
- Fix distant scenery (such as buildings beyond a fence) missing with widescreen proportions or a wider field of view. The engine's level-of-detail angle now widens with the camera, so distant objects keep their original detail.
- Fix buildings seen through an opening (such as beyond the fence in the rain mission) still cut off at the screen edges at a high field of view. The engine's clip for openings between areas now uses the widened view; the HUD keeps its original layout.
- The field of view's 100% is now the game's own horizontal angle (67.4° in the first mission) on any screen. With widescreen proportions the picture is no longer stretched and keeps that angle; higher values show more at the sides (about 133% matches the previous widescreen default). The F10 label shows the angle actually rendered; it previously assumed a 70° camera.

## 0.3.0

- Turn on the game clock fix (`timer`) by default in the shipped INI and the installer. Without it, game time runs slower above 60 FPS: 0.9375 game seconds per second at 240 FPS, 0.703 at 360, and nearly stopped above 1024. With it, the engine clocks hold real time from 60 to about 1500 FPS.
- Add resolution, display mode and field of view to the F10 panel, with a help line for the selected row. Resolution and display mode are written to `HitmanContracts.ini` and apply after a restart. The original lines are kept in `[original]` of `contracts-enhanced.ini`.
- Add the experimental `aspect` fix, off by default. It draws the gameplay camera in the screen's proportions instead of stretching the 4:3 lens: the vertical view stays and the horizontal view widens (Hor+). The correction is made in the engine's camera packet, so the skinned character and the weapons it holds stay together and the HUD keeps the original lens, so it stays in the screen corners as in the original game. The camera's clip planes widen with it, so the scenery at the new sides is drawn. Earlier versions left weapons floating beside the hands, hid the HUD or left the sides empty. The installer offers it unchecked. The development `[horplus]` setting is no longer read.
- Both apply only to the 70-degree gameplay camera, so the main menu and its 3D logo keep their framing.
- The field of view changes the gameplay camera inside the engine, live, from 70% to 140%. The patch sets the ZHM2CameraClass angle in each camera packet, and widens the packet's clip planes, so drawing and culling widen together. Menus, the logo and other cameras keep their angle. Part of the HUD moves with wider values.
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
