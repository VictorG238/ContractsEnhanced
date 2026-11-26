# Known issues and open checks

- `CONFIRMED` A first-mission projection keeps a 4:3 matrix ratio at 1920×1080. The experimental `aspect` fix (0.3.0, off by default) and the F10 field of view change the gameplay camera inside the engine's camera packet. `CONFIRMED` in the game: D3D-only corrections showed culled scenery when widening and left held weapons beside the skinned hands. `OPEN`: cutscene and scope cameras keep the 4:3 stretch; HUD, map and inventory need a check with `aspect` on.
- `OPEN` The F10 resolution and display mode rows have not been checked in the game, including whether the game rewrites `HitmanContracts.ini` at exit.
- `CONFIRMED` A wider field of view moves part of the HUD (the bottom-left meter) toward the screen centre, because it is drawn with the gameplay camera. `OPEN`: cutscene, scope and first-person behavior at non-default values.
- `CONFIRMED` The local Direct3D 8 runtime rejected 2560×1080 in fullscreen. An ultrawide 1280×540 window displayed the first mission with the native projection. `OPEN`: fullscreen ultrawide on an adapter exposing the mode and correct framing across aspect ratios.
- `CONFIRMED` Without `timer`, game time runs slow above 60 FPS (0.9375 at 240, 0.703 at 360) and nearly stops above 1024 FPS. With `timer` all three engine clocks hold real time up to about 1500 FPS (EXP-004).
- `OPEN` The main clock fix has a narrow scope. Timing for movement, physics, other tick conversions, NPC behavior, animation, sound, cutscenes and input needs its own checks at high FPS.
- `OPEN` OpenGL, retail and other store builds, ReShade and other graphics wrappers, and multiple-monitor behavior are outside the verified configuration.
- `OPEN` UI-only menu scaling, cursor hit-testing, HUD, map and inventory geometry, and HD fonts remain under investigation. The 0.2.0 projection experiment was retired after it reframed the 3D main-menu scene. [Fix catalog](FIXES.md)
