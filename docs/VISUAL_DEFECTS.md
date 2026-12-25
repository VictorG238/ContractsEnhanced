# Visual defects inventory and roadmap

This is the work list for the rendering defects of the PC version, one entry per defect, in the order we plan to fix them. Each entry keeps its evidence, its open questions and its status. Engine findings still go to the [function registry](FUNCTION_REGISTRY.md), fixes to the [fix catalog](FIXES.md) and runs to the [research log](RESEARCH_LOG.md).

## Source

- Owner's visual inventory (PDF, 4 pages, 8 side-by-side comparisons, 2026-11-28) built from frames of a 2:02 comparison video by the channel Manic Panic. The video compares the Steam PC build's Direct3D renderer with its OpenGL renderer (`DrawDll RenderOpenGL.dll`) and points out each defect in subtitles.
- The video does not show a console frame. The owner reports that the same defects are known from comparisons with the PS2 and other console versions. Target appearance for entries without a clear "correct" side needs a console reference (see VD-01a, VD-03b, VD-08).
- `CONFIRMED` the executable embeds both renderers: it contains the names `RenderD3D.dll` and `RenderOpenGL.dll` and imports both `d3d8.dll` and `OPENGL32.dll` ([executable analysis](EXECUTABLE_ANALYSIS.md)). Both renderers draw the same scene data, so `INFERRED`: a defect that appears with D3D and not with OpenGL comes from the D3D back end (the renderer code, the D3D8 runtime or the driver), not from the level data. Exception found in EXP-009: only D3D applies the level's post-filter settings, so those can also cause a difference.
- Every observation below is `CONFIRMED` only as a frame of the video. Nothing is reproduced locally yet. Camera positions differ between the two sides of most comparisons, so they are not pixel comparisons.

## Strategy

1. **Use OpenGL as a reference renderer, with care.** For each effect, capture the D3D8 draw (render states, texture stage states, texture formats, FVF or vertex shader, primitive type) and the matching OpenGL calls, and compare what each back end asks the hardware to do. `INFERRED` in [EXP-005](RESEARCH_LOG.md#exp-005--main-menu-post-filter-vd-01): OpenGL draws no post filter (glow, light beams, colour grade) at any `PostFilterLOD`, so "fixed in OpenGL" can mean "without the post filter". It also has no rain splashes (VD-04). `CONFIRMED` for the main menu against PS2 frames: the post filter is part of the console look, so there OpenGL was wrong and D3D right. Each D3D-only entry is first compared with D3D at `PostFilterLOD 0` (P0.8) to separate post-filter differences from scene-draw differences, and the console decides which side is correct.
2. **Separate game code from platform.** Run the D3D renderer once on a different D3D8 implementation (for example DXVK's d3d8 or dgVoodoo 2; both are third-party downloads that need the owner's approval). If a defect disappears there, it is a capability or driver difference in the Windows D3D8 path, and the fix is to give the renderer what it expects. If it stays, it is in the renderer's own code.
3. **Fix in the proxy first.** Most candidate causes are render or texture-stage state, which `d3d8_proxy.cpp` can correct at the D3D8 boundary without engine patches. Engine patches follow the hash and original-byte rules in [AGENTS.md](../AGENTS.md).
4. **Group by cause, not by scene.** Window rain (VD-01b, VD-05, VD-06) and smoke (VD-02, VD-03a) are each one effect seen in several places, so each group gets one investigation.
5. Switching players to OpenGL is not the answer: OpenGL loses the tube glow (VD-03b), the mod's fixes are D3D8-only, and OpenGL is outside the verified configuration ([known issues](KNOWN_ISSUES.md)). It can be documented as a workaround until each fix ships.

## Phase 0 — reproduction and tooling (shared by every entry)

| Step | Purpose | Status |
|---|---|---|
| P0.1 | Isolated copy under `samples/local/` with two launch profiles, D3D and OpenGL, differing only in `DrawDll`. ReShade's `opengl32.dll` stays out of the copy. | Done: `samples/local/game`, hash-matched; `DrawDll` switched per run. |
| P0.2 | Reach each scene quickly: `DefaultScene` per mission and a save near each spot. Identify the missions marked "to identify" below. | Main menu done (`DefaultScene=MainMenu.gms`). Every scene captured in the live game by the owner and identified from its textures ([EXP-006](RESEARCH_LOG.md#exp-006--mission-captures-of-the-video-scenes-vd-02-to-vd-08)). Missions known for every scene, and the owner's exact camera can be replayed in the isolated copy ([EXP-007](RESEARCH_LOG.md#exp-007--fence-culling-vd-08)). |
| P0.3 | Diagnostic D3D8 frame capture in the proxy: on a hotkey, log one frame's draws with their render states, texture stage states, bound texture formats and sizes, FVF or shader handle and primitive counts. | Done: `[capture]` ([fix catalog](FIXES.md#proxy-diagnostics)), F11 or `AtPresent`, textures saved as PNG. `Vertices=1` adds texture matrices and vertex colours (EXP-009). Still missing: the final image. |
| P0.4 | OpenGL reference capture of the same frames (apitrace supports both D3D8 and OpenGL; third-party download, needs approval). | `OPEN`; screenshots of the game window (`PrintWindow`) cover visual comparisons for now. |
| P0.5 | Cheap discriminators in D3D, one at a time: `DisableBump 0/1`, `DisableDXT 0/1`, `WeatherEffects 0/1`, `PostFilterLOD`, `ShadowDetail`. The local `HitmanContracts.ini` runs with `DisableDXT 1` and `DisableTrilinearFiltering 1`, which must be ruled out as causes. | `PostFilterLOD` done for the menu (EXP-005). `DisableDXT 1` keeps soft alpha on the smoke (A8R8G8B8) and the rain streaks (A4R4G4B4) (EXP-006); `DisableDXT` reduces colours whatever its value, only removing the line turns it off (EXP-010, VD-09). The other switches `OPEN`. |
| P0.6 | Alternative D3D8 implementation run (strategy step 2). | `OPEN`, needs approval. Lower priority: the runtime refuses nothing the renderer needs (EXP-005). |
| P0.7 | Console reference frames (PS2 or Xbox) for VD-01a, VD-01b, VD-03b and VD-08: the menu during a lightning flash, the blue room's tubes, the fence. | Menu done (two PS2 frames, 2026-11-28); tubes, fence and every scene of step 2 `OPEN`. |
| P0.8 | For each D3D-only entry, compare D3D at `PostFilterLOD 2` and `0` in the same scene. | Menu (EXP-005), slaughterhouse (EXP-009), shop windows and river (EXP-012), restaurant (EXP-013) done. |

## Defects

Status values: `OPEN` (not started), `REPRODUCED`, `CAUSE FOUND`, `FIX IN TEST`, `FIXED` (confirmed in the game).

### Group A — rain on window glass

#### VD-05 — rain on interior windows

- Video 01:08–01:23, room with a standing lamp, wood panelling and a patterned floor (mission `C03-1`). The author says the window rain effect is broken "in most windows of the game"; OpenGL draws it.
- Observed: in the D3D frame the window panes show no running-water layer; the OpenGL frame shows it. The camera turns between frames.
- `HYPOTHESIS`: the glass uses a texture-stage effect that the D3D path loses: bump environment mapping (`D3DTOP_BUMPENVMAP` with a `V8U8`/`L6V5U5` map), a texture-coordinate transform (`D3DTSS_TEXTURETRANSFORMFLAGS`) for the scrolling droplets, or an alpha-blend state. P0.5 (`DisableBump`) is the first discriminator.
- `CONFIRMED` in two manor captures ([EXP-006](RESEARCH_LOG.md#exp-006--mission-captures-of-the-video-scenes-vd-02-to-vd-08)): D3D does draw a streak layer on the glass, a dim 128×64 texture (mean brightness 26 of 255) added with `SRCALPHA/ONE` after the panes, with no texture transform and no bump stage. `OPEN`: whether it is visible in the final image, whether the post filter hides it, and whether the console version animates it.
- `CONFIRMED` cause ([EXP-008](RESEARCH_LOG.md#exp-008--main-menu-light-and-rain-vd-01)): the streak layer is a scrolling texture that D3D draws still, the same defect as VD-01b. The third branch of the hypothesis above (texture transform) was the right one; EXP-006 recorded "no texture transform" because the flag was off.
- Fix: [`scroll`](FIXES.md#scroll). `CONFIRMED` in the isolated game at both captured views: without it nothing moves on the glass, with it the rain runs down and the rest of the room is unchanged.
- Status: `FIX IN TEST`; off by default until the owner has seen it while playing. `OPEN`: other missions' windows, one by one.

#### VD-01b — rain on the main-menu window

- Video 00:00–00:18, main menu (47 on a chair beside an arched window). In OpenGL the glass shows droplets across the whole window; in D3D the glass is nearly invisible outside the light shaft and frosted inside it.
- `CONFIRMED` reproduced in the isolated copy ([EXP-005](RESEARCH_LOG.md#exp-005--main-menu-post-filter-vd-01)). The glass draw is the same in both renderers' output: a static droplet texture drawn twice, lit by the lightning flash. In D3D the post filter's blue beam saturates the window (brightness 119–130 against OpenGL's 42) and hides the droplets outside the beam. With `PostFilterLOD 0`, D3D shows the droplets across the whole glass as OpenGL does.
- `INFERRED`: this is not a glass or rain defect but the post filter (see VD-01a). It is not yet evidence about VD-05 and VD-06, whose scenes still need the P0.8 comparison.
- `CONFIRMED` against the owner's PS2 frames (2026-11-28, see VD-01a): during a flash the PS2 also floods the window with the blue beam, with the droplets visible through it, as D3D does.
- `CONFIRMED` cause ([EXP-008](RESEARCH_LOG.md#exp-008--main-menu-light-and-rain-vd-01)), reported by the owner on 2026-12-25: the rain should run down the glass. The level sets the water texture in motion, OpenGL moves it, and D3D submits the movement as a texture matrix without switching texture matrices on, so the droplets stand still. The earlier "not a defect" verdict compared single frames and missed the movement.
- `CONFIRMED` not a defect: the rain's light on the floor uses the same texture, stretched further, so its large drops move 1.5 times faster than those on the glass. It is in the level data and equal in both renderers.
- Owner's decision (2026-12-25): the floor should run at the window's speed all the same. `scroll` now does it, for this floor only.
- Fix: [`scroll`](FIXES.md#scroll). Status: `FIX IN TEST`; off by default until the owner has seen it.

#### VD-06 — red shop windows on the street

- Video 01:23–01:37, street at night in the rain, neon "Dirty Rabbit" sign, motorcycle, two red display windows (mission `C06-2`). The author calls it another broken window; the second frame is not labelled with its renderer.
- Observed: the left window in the first frame has a dotted rectangular outline that is weaker in the second.
- `CONFIRMED` cause ([EXP-012](RESEARCH_LOG.md#exp-012--red-shop-windows-and-river-splashes-vd-06-vd-04)): the same as VD-05. The rain layer on both panes is a scrolling texture that D3D draws still. The dotted outline is a string of lights around the left window, also a scrolling texture, so it should run. It is not a defect in itself.
- `INFERRED`: the video's second frame is OpenGL, from its colours, which D3D has at `PostFilterLOD 0`.
- Fix: [`scroll`](FIXES.md#scroll). `CONFIRMED` in the isolated game at the owner's camera: the rain runs down the panes and the lights run, and both stand still without it.
- Status: `FIX IN TEST`; off by default until the owner has seen it.

### Group B — smoke and haze

#### VD-02 — smoke in the slaughterhouse corridor

- Video 00:18–00:35, corridor with a hanging carcass, a ceiling vent and blood on the floor (the start of mission `C01-2`). The author says the smoke is broken in D3D and correct in OpenGL.
- Observed: D3D draws the haze and the whole corridor grey; OpenGL draws them blue-green. The bright lamp at the ceiling of the D3D frame is the post filter's glow.
- `CONFIRMED` in [EXP-009](RESEARCH_LOG.md#exp-009--slaughterhouse-smoke-and-blue-room-vd-02-vd-03): the smoke sprites are drawn right. With `PostFilterLOD 0`, D3D shows the same smoke and room as OpenGL. The grey comes from one pass of the D3D post filter, whose colour tables mix each channel with a sixth of each of the others.
- `CONFIRMED`: those tables are the mission's own data, not a mistake of the renderer. `OPEN`: whether the PS2 shows this scene grey too.
- Ruled out: the texture transform left on by earlier draws (it moves the sprites by one texel), red and blue swapped in the vertex colours, and more smoke at higher frame rates.
- Fix: [`smoke`](FIXES.md#smoke), which leaves that pass out. It follows OpenGL, which the owner takes as correct here.
- Status: `FIX IN TEST`; off by default until the owner has seen it.

#### VD-03a — smoke in the blue room

- Video 00:35–00:52, tiled room with blue neon tubes along the ceiling (mission `C01-2`). The author says the smoke is broken again in D3D and correct in OpenGL.
- `CONFIRMED` in the lounge of `C01-2` (engine name `C01-2_1st_Party_Room_101`): same cause as VD-02, the same colour tables. `INFERRED`: it is the video's room, from its tubes, beams, tiles and blue flowerpots.
- Fix: [`smoke`](FIXES.md#smoke), as for VD-02.
- Status: `FIX IN TEST`; off by default until the owner has seen it.

#### VD-03b — glow of the blue tubes (constraint)

- Same scene: OpenGL draws the tubes as thin lines and loses most of the halo that D3D draws. The author calls OpenGL "also broken" here.
- This is not a D3D defect. It is a constraint on the Group B fix: the tube glow must survive.
- `CONFIRMED` in [EXP-009](RESEARCH_LOG.md#exp-009--slaughterhouse-smoke-and-blue-room-vd-02-vd-03): the halo belongs to the D3D post filter and disappears with `PostFilterLOD 0`. With the `smoke` fix the tubes keep it and are blue instead of pale. `OPEN`: which halo matches the console version (P0.7).

### Group C — water and weather

#### VD-04 — bright dots on the river

- Video 00:52–01:08, river at night in the rain, inflatable boat by the bank, reeds. The author says the river is "completely broken" in D3D and fixed in OpenGL.
- Observed: D3D covers the water surface with many bright round dots; OpenGL draws a smooth surface with the rain streaks still visible.
- `CONFIRMED` reproduced (2026-12-25): the start view of mission `C03-1` shows the inflatable boat, the reeds and the dots on the water.
- `HYPOTHESIS`: rain splash or ripple sprites drawn with the wrong size or blending (point sprites and `D3DRS_POINTSIZE`/`POINTSCALE` behave differently between D3D8 implementations), or a water reflection or bump stage failing to one texel. P0.6 is a strong discriminator here.
- `CONFIRMED` in the owner's river capture ([EXP-006](RESEARCH_LOG.md#exp-006--mission-captures-of-the-video-scenes-vd-02-to-vd-08)): no point sprites are used. The rain draws 1430 splash quads from an atlas of round soft dots, additive and with fog off, then 16000 streak triangles. Shiny objects get an additive camera-reflection pass with a texture of bright blobs.
- `CONFIRMED` cause ([EXP-012](RESEARCH_LOG.md#exp-012--red-shop-windows-and-river-splashes-vd-06-vd-04)): the dots are the rain's splashes, and the post filter plays no part. Each splash is an upright picture centred on the surface, so its lower half lies below it. Solid ground hides that half. The water does not, because it is drawn later and leaves no depth, so the river shows whole balls.
- `CONFIRMED` static: OpenGL's version of the splash routine is empty. OpenGL has no splashes on any surface of any mission, so its clean river is a missing effect and not the right picture.
- Fix: [`splash`](FIXES.md#splash), which cuts every splash at the surface. The river then shows small splashes, and the ones on the ground look as before.
- `CONFIRMED` in the owner's recording of the Xbox 360 version (2026-12-25): it shows the same whole balls on the same river, about as many as the PC's. The dots are therefore part of the console's picture, and `splash` departs from it on purpose. `OPEN`: the PS2.
- Status: `FIX IN TEST`; off by default until the owner has seen it.

#### VD-07 — rain falling inside a building

- Video 01:37–01:53, restaurant room with banquettes, a round table, Chinese-pattern window frames and red lanterns outside (mission `C08-3`). The author says it rains inside with D3D and not with OpenGL. This is separate from rain on the glass.
- Observed: in D3D the room has a haze and the windows look fogged; in OpenGL the windows are clear and the room is not hazy.
- `HYPOTHESIS`: rain is limited to outdoor volumes by a test that the D3D path does not apply: depth test or depth bias on the rain draws, a stencil mask (the depth-stencil format the renderer picks may lack stencil), or a clip-plane state (`D3DRS_CLIPPLANEENABLE`). Compare the rain draw's depth and stencil states with OpenGL.
- `CONFIRMED` in the owner's restaurant capture ([EXP-006](RESEARCH_LOG.md#exp-006--mission-captures-of-the-video-scenes-vd-02-to-vd-08)): the rain is drawn with the same states as outdoors (depth test `LESSEQUAL`, no depth write, no stencil, no clip plane), 6424 splash triangles and 9000 streak triangles. The depth-stencil surface is D24S8, so stencil is available.
- `CONFIRMED` reproduced and cause found ([EXP-013](RESEARCH_LOG.md#exp-013--rain-inside-the-restaurant-vd-07)): the game passes the rain with clip planes, the volume seen through the window. The shared routine, which OpenGL always uses, skips drops outside them. The D3D routine with a vertex shader never reads them, so streaks fall in front of the walls and the furniture. The third branch of the hypothesis above (clip planes) was the right one, but in the routine and not in a render state.
- `CONFIRMED` the haze is a separate matter: with `PostFilterLOD 0` the room is neutral and the windows are clear. It is the mission's post filter. `OPEN`: whether a console shows it, and whether the owner wants it changed as in VD-02.
- Fix: [`indoorrain`](FIXES.md#indoorrain), for the rain only.
- Status: `FIX IN TEST`; off by default until the owner has seen it.

### Group D — lighting and geometry

#### VD-01a — main-menu lighting

- Video 00:00–00:18. D3D's ambient light is colder and its blue light shaft through the window is very intense; OpenGL lights the room warmer and draws a different, weaker shaft. The author calls the menu lighting broken.
- `CONFIRMED` in [EXP-005](RESEARCH_LOG.md#exp-005--main-menu-post-filter-vd-01): with `PostFilterLOD 0` D3D has OpenGL's warm tint and no beam. The cold tint and the beam come from the D3D post filter: an occlusion pass of the scene drawn black over white, a 640×360 chain of four-tap blurs and pixel shaders 1–6 combined into the scene. One scene-draw difference remains: D3D's flash also lights 47 and the floor, OpenGL's only the window.
- `CONFIRMED` against two PS2 frames from the owner (one ambient, one flash; `samples/local/exp-005/ps2-*.png`): the PS2 has the cold blue-grey tint and the strong blue beam through the window, with the window-frame pattern on the floor. Measured on the 4:3 centre of each frame, the ambient blue/red ratio is 1.28 on the PS2, 1.10 in D3D and 0.74 in OpenGL; in the flash 1.78 on the PS2, 1.80 in D3D and 0.89 in OpenGL. D3D with the post filter is the faithful renderer here and OpenGL is the outlier; the video's verdict is reversed for this entry.
- `OPEN`, low confidence (single video frames, flash timing not aligned): D3D lights 47 and the right side of the room more during the flash (luminance 71 against 43); in ambient light the PS2 keeps a faint blue glow at the top of the window that D3D lacks (25 against 9); the PS2 picture is softer overall. Time-aligned PS2 footage of a whole flash cycle is needed before changing anything.
- Owner's decision (2026-12-25): the menu should have OpenGL's warm lamp. This departs on purpose from the PS2 frames, where the lamp is cold.
- `CONFIRMED` causes ([EXP-008](RESEARCH_LOG.md#exp-008--main-menu-light-and-rain-vd-01)): the lamp turns white in one pass, the post filter's last colour table; the beam breaks into thin rays because the blur's sample distance grows with the resolution.
- Fixes: [`menulight`](FIXES.md#menulight) for the colour, [`glow`](FIXES.md#glow) for the beam. Still different from the PS2, `OPEN`: its beam is a wider haze that also covers 47.
- Status: `FIX IN TEST`; both off by default until the owner has seen them.

#### VD-08 — missing fence segments (back-face culling)

- Video 01:53–02:02, square at night with a tree inside a low fence, police car and armed police (mission `C01-1`). As the camera moves around the tree, fence segments stop drawing. The author attributes it to back-face culling on PC and does not show OpenGL.
- `CONFIRMED` cause ([EXP-007](RESEARCH_LOG.md#exp-007--fence-culling-vd-08)): the fence is one layer of faces whose material lacks the engine's "twosided" flag, so its far half is culled. Both renderers obey the flag; `INFERRED`: OpenGL shows the same loss, and the defect is in the level data.
- `CONFIRMED` in a pair of pictures in [issue 1](https://github.com/VictorG238/ContractsEnhanced/issues/1), posted by a player: the PS2 draws the whole fence, while the later HD version loses its far half as the PC does.
- Fix: [`twosided`](FIXES.md#twosided), limited to this fence's texture. `CONFIRMED` in the isolated game at both captured views.
- Status: `FIXED` in 0.5.1; the owner confirmed it while playing (2026-12-25). In 0.5.0 it did nothing together with `textures` and a `DisableDXT` line.

#### VD-09 — stepped light beam over the club's dance floor

- Reported by the owner (2026-12-25), not in the video. In mission `C01-2` the beam under the dancer's cage ends in blocky steps with a green rim.
- `CONFIRMED` cause ([EXP-010](RESEARCH_LOG.md#exp-010--stepped-light-beam-in-the-club-vd-09)): with a `DisableDXT` line in `HitmanContracts.ini`, the game unpacks its compressed textures into 16-bit ones. The beam's texture is left with 16 levels per colour, and the scene adds up to 66 copies of it. Not caused by the other fixes: the original shows it too.
- Fix: [`textures`](FIXES.md#textures), which applies to every texture of every mission.
- Status: `FIX IN TEST`; off by default until the owner has seen it.

#### VD-10 — character shadows darkened twice

- Not in the video. [Issue 1](https://github.com/VictorG238/ContractsEnhanced/issues/1) quotes PCGamingWiki, which lists "incorrect shadow depth" as unfixed and gives no details.
- `CONFIRMED` reproduced ([EXP-014](RESEARCH_LOG.md#exp-014--shadows-darkened-twice-and-the-enforcers-scope-vd-10-vd-11)): at the start of `C06-2`, 47's shadow has a hard edge near his feet. It leaves 68% of the light on the asphalt and 46% on the cobbles.
- `CONFIRMED` cause: the cobbles are a second layer over the asphalt, and the renderer applies the shadow once to each layer that receives it.
- `INFERRED`: this is the wiki's "incorrect shadow depth". `OPEN`: what a console shows. OpenGL is no reference here: it draws no character shadows at all.
- Fix: [`shadows`](FIXES.md#shadows).
- Status: `FIX IN TEST`; off by default until the owner has seen it.

#### VD-11 — the Enforcer's scope loses its cross

- Not in the video. Same source as VD-10: "sniper reticle overlapping with world".
- `CONFIRMED` reproduced (EXP-014) at the start of `C03-1` with the Enforcer rifle, looking down at the river: the scope shows no cross.
- `CONFIRMED` by the owner on 2026-12-25, who tried the game's other sniper rifles in the same place: their crosses are always drawn. Only the Enforcer's fails.
- `CONFIRMED` cause: the material of that one cross lacks the "no depth test" flag that every other part of the scope has, so the world can hide it. `CONFIRMED` in the captured projections: the scene behind the scope has a near plane of 50 units and the scope one of 5. The cross stands 505 units ahead, which in the depth buffer equals 5050 units of the scene, about 50 metres.
- `CONFIRMED` OpenGL shows the cross at the same view, although its material setup reads the same flag (`0x5f90e6`). `OPEN`: why.
- Fix: [`reticle`](FIXES.md#reticle).
- Status: `FIX IN TEST`; off by default until the owner has seen it.

#### VD-12 — still smoke over the club's lamps

- Not in the video. [Issue 1](https://github.com/VictorG238/ContractsEnhanced/issues/1) lists "static fog" without details. The owner found it in mission `C01-2` (2026-12-25): the smoke over the floor lamps of the lounge beside the dance floor does not move.
- `CONFIRMED` reproduced ([EXP-015](RESEARCH_LOG.md#exp-015--still-smoke-over-the-clubs-lamps-vd-12)), also in the lounges on the floor above. `INFERRED`: this is the issue's "static fog".
- `CONFIRMED` cause: the smoke is a scrolling texture on flat cards that go through a vertex shader. The engine hands the shader the texture's offset in a place where it is multiplied by 0. OpenGL moves the smoke.
- Fix: [`scroll`](FIXES.md#scroll).
- Status: `FIX IN TEST`; off by default until the owner has seen it.

## Order of work

1. Phase 0 steps P0.1–P0.3 and P0.5 (no third-party software). Done for the main menu.
2. P0.8 in every D3D-only scene (VD-02, VD-03a, VD-04, VD-05, VD-06, VD-07): D3D at `PostFilterLOD 2` and `0`, with a capture at each. This splits the list into post-filter entries and scene-draw entries.
3. Scene-draw entries: Group A, VD-04 and VD-07 have a fix in test. Group B turned out to be the post filter; fix in test. Every entry of the video now has a fix; next is the owner's play-through of each.
4. Post-filter entries found in step 2, each against a console reference: keep the post filter where the console has it, and tune a specific pass only where the console clearly differs or the owner decides otherwise (VD-01a, VD-02, VD-03a).
5. VD-08: moved first at the owner's request (2026-12-25); fixed in 0.5.1.

Each fix gets its own `contracts-enhanced.ini` section, stays off until confirmed in the game, and leaves the original rendering unchanged when disabled or when its checks fail.
