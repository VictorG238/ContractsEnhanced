# Known issues and open checks

- `CONFIRMED` A first-mission projection keeps a 4:3 matrix ratio at 1920×1080. Camera, HUD, menu, map and offscreen passes need finer separation before changing the projection.
- `CONFIRMED` The local Direct3D 8 runtime rejected 2560×1080 in fullscreen. An ultrawide 1280×540 window displayed the first mission with the native projection. `OPEN`: fullscreen ultrawide on an adapter exposing the mode and correct framing across aspect ratios.
- `OPEN` The main clock fix has a narrow scope. Timing for movement, physics, other tick conversions, NPC behavior, animation, sound, cutscenes and input needs its own checks at high FPS.
- `OPEN` OpenGL, retail and other store builds, ReShade and other graphics wrappers, and multiple-monitor behavior are outside the verified configuration.
- `OPEN` UI-only menu scaling, cursor hit-testing, HUD, map and inventory geometry, and HD fonts remain under investigation. The 0.2.0 projection experiment was retired after it reframed the 3D main-menu scene. [Fix catalog](FIXES.md)
