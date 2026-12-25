# Install Contracts Enhanced

Supported game: the Windows Steam release of Hitman: Contracts (app `247430`, build `172034`, executable
`1.0.0.175`, SHA-256 `189f8ce2e40603db1387266e960fcf102c479ad4de83d31b1cbfe3647b6cd702`). The engine fixes check that
hash before changing anything and stay inactive on any other executable; the frame-rate limit and the settings panel
work on any version. Only the Direct3D renderer (`DrawDll RenderD3D.dll`, the default) is supported.

## Installer

1. Exit the game and run `ContractsEnhanced-Setup-<version>.exe`. Choose your language.
2. Read the page that lists what is installed, then choose the fixes. A new configuration enables the F10 settings
   panel, the frame-rate limit at your monitor's refresh rate, the game clock fix and the ten visual fixes (one option
   for all of them). The widescreen proportions are experimental and off by default.
3. Confirm the detected Steam folder, or browse to the folder that contains `HitmanContracts.exe`. Setup refuses a
   folder that already has a `d3d8.dll` from another mod, asks before installing on an untested game version, and
   reports a folder that cannot be written without administrator rights.
4. Start the game through Steam and press **F10** in the main menu.

On update the installer keeps your `contracts-enhanced.ini` and only sets the `Enabled` keys of the fixes to your
choices. Visual fixes that you switched off by hand stay off as long as another one is on. Uninstall from Windows Settings > Apps > Installed apps > Contracts Enhanced: it removes `d3d8.dll`,
`contracts-enhanced.ini`, `contracts-enhanced.log` and the `Contracts Enhanced Support` folder. It does not remove a
`d3d8.dll` that another mod put in place.

## Manual ZIP installation

1. Exit the game. Open its install folder using Steam's **Browse local files**.
2. Copy `d3d8.dll` and `contracts-enhanced.ini` next to `HitmanContracts.exe`. If a `d3d8.dll` is already there, it
   belongs to another setup: keep it and do not install. Contracts Enhanced does not chain-load another Direct3D 8
   wrapper.
3. Open `contracts-enhanced.ini`, enable the features you want, then start the game normally. To undo the
   installation, remove the two files added in step 2 and `contracts-enhanced.log`.

| Section and key | Values |
|---|---|
| `[settings] Enabled` | `1` enables the F10 panel. It also enables the frame-rate limit and the field of view that the panel controls. |
| `[settings] FovPercent` | Field of view in percent of the game's own, `70`–`140` (default `100`). `100` is the game's normal angle across the screen; with `[aspect]`, screens wider than 16:9 show more at the sides. Set live from the panel. |
| `[framelimit] Enabled` | `1` enables the frame-rate cap, `0` leaves the native cadence (unless the panel is enabled). |
| `[framelimit] MaxFps` | `0` (default): the monitor refresh rate, with a 60 FPS fallback. `-1`: unlimited. Otherwise a fixed value clamped to 15–1000. |
| `[timer] Enabled` | `1` (default) keeps game time at real speed above 60 FPS on the supported build, `0` uses the native truncating clock. |
| `[aspect] Enabled` | `1` draws the 3D view in the screen's proportions instead of the stretched 4:3 lens. Experimental, `0` by default. |
| `[twosided] Enabled` | `1` draws the far half of the fence around the tree outside the asylum (mission `C01-1`), which the original game leaves out. `0` by default. |
| `[scroll] Enabled` | `1` moves scrolling textures, such as the rain running down the main menu's window, which Direct3D draws still. The smoke cards, such as the ones over the lamps beside the club's dance floor (mission `C01-2`), move on Steam 1.0.0.175 only. `0` by default. |
| `[menulight] Enabled` | `1` gives the main menu's lamp its warm colour, as in the OpenGL renderer. Steam 1.0.0.175 only. `0` by default. |
| `[smoke] Enabled` | `1` gives the slaughterhouse (mission `C01-2`) its blue-green smoke and walls, as in the OpenGL renderer, and keeps the glow of its lamps and tubes. `0` by default. |
| `[textures] Enabled` | `1` keeps the colours of textures smooth when `HitmanContracts.ini` has a `DisableDXT` line (with any value), which otherwise breaks soft lights into steps. Steam 1.0.0.175 only. `0` by default. |
| `[glow] Enabled` | `1` keeps light beams and glow as soft at high resolutions as at 640×480. `0` by default. |
| `[splash] Enabled` | `1` draws the rain's splashes on water as splashes instead of round balls, as on the river of mission `C03-1`. Steam 1.0.0.175 only. `0` by default. |
| `[indoorrain] Enabled` | `1` keeps the rain out of rooms seen from inside, such as the restaurant of mission `C08-3`. Steam 1.0.0.175 only. `0` by default. |
| `[shadows] Enabled` | `1` gives each character's shadow one even darkness, where the game darkens it twice on ground made of two layers, such as the cobbles where mission `C06-2` starts. Steam 1.0.0.175 only. `0` by default. |
| `[reticle] Enabled` | `1` always shows the cross of the Enforcer rifle's scope, which the original hides behind anything within about 50 metres. `0` by default. |
| `[log] Level` | `0` silent, `1` setup and fix status, `2` adds projection and frame cadence diagnostics. |
| `[capture] Enabled`, `Key`, `AtPresent`, `Vertices` | Rendering research only, off by default. Logs device capabilities, format checks, texture creation and `ValidateDevice` results; the key (default 122, F11) or the present count `AtPresent` writes one frame's draws and textures to `contracts-enhanced-capture\`. `Vertices=1` adds texture matrices and vertex colours. |

## Using the panel

Press **F10** in the active game window to open the panel; a hint on the main menu points to it. Use the mouse or the
arrow keys and Enter; F10 or Escape closes it. The game keeps running while the panel is open.

- **Resolution** and **display mode** are written to `HitmanContracts.ini` (the game's own settings file) and apply
  after restarting the game. The original lines are kept in `[original]` of `contracts-enhanced.ini`.
- **Field of view** applies live in missions, from 70 % to 140 %. The default, 100 %, is the game's normal angle across the screen (67° in the first mission). With widescreen proportions a 16:9 screen then shows less at the top and bottom than the stretched original; 135 % brings that height back and shows more at the sides.
- **Frame rate limit** applies live: monitor refresh, 30, 60, 75, 90, 120, 144, 165, 240, 360 or unlimited.
- **Restore defaults** sets the field of view to 100 % and the limit to the monitor refresh rate.

Restart the game after editing `contracts-enhanced.ini` by hand. A cap leaves the game's VSync and display mode
settings in effect; a lower limit in the game or the graphics driver still applies.

## Known limits

- Cutscenes and the sniper scope keep the original 4:3 stretch with the widescreen proportions.
- Retail, GOG and other store builds, OpenGL, other graphics wrappers and multiple monitors have not been tested.

More: [known issues](KNOWN_ISSUES.md) and the [fix catalog](FIXES.md).
