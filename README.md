# Contracts Enhanced — Hitman: Contracts widescreen fix, FOV fix and high-FPS fix (PC)

<a href="https://www.moddb.com/mods/contracts-enhanced" title="View Contracts Enhanced on ModDB" target="_blank"><img src="https://button.moddb.com/rating/medium/mods/75597.png" alt="Contracts Enhanced" /></a>

By **Aquiles / Victor Baeza** ([@VictorG238](https://github.com/VictorG238)). Sister project of
[Hitman 2 Enhanced](https://github.com/VictorG238/Hitman2Enhanced).

[![build](https://github.com/VictorG238/ContractsEnhanced/actions/workflows/build.yml/badge.svg)](https://github.com/VictorG238/ContractsEnhanced/actions/workflows/build.yml)
[![latest release](https://img.shields.io/github/v/release/VictorG238/ContractsEnhanced)](https://github.com/VictorG238/ContractsEnhanced/releases/latest)
[![license: MIT](https://img.shields.io/badge/license-MIT-blue)](LICENSE)

**[Download the latest installer](https://github.com/VictorG238/ContractsEnhanced/releases/latest)**

**Contracts Enhanced** is a free, open-source fix pack for **Hitman: Contracts** (2004, IO Interactive, Glacier
engine; sometimes searched as *Hitman 3: Contracts*) on modern Windows 10/11 PCs — Steam version 1.0.0.175. It draws
the game in your **screen's proportions (16:9, 16:10, 21:9 ultrawide) instead of stretching the 4:3 image**, adds an
adjustable **field of view (FOV)** that really shows more of the scene, keeps the **game speed correct** at high
frame rates (**144 Hz, 165 Hz, 240 Hz** monitors), caps the **FPS** at your monitor's refresh rate and adds an
**in-game settings panel (F10)** for resolution (1080p, 1440p, 4K), display mode, FOV and FPS limit. One-click
installer in 14 languages, fully uninstallable.

Nothing in the game is modified on disk: the fixes run in memory through a `d3d8.dll` proxy (Direct3D 8 wrapper)
while the game is running.

## What it fixes

| Fix | Effect |
|---|---|
| `settings` | In-game settings panel (**F10**): resolution, display mode, field of view (70–140 %) and frame-rate limit, with a help line for every row. A hint on the main menu shows where to find it |
| `framelimit` | Caps the frame rate (default: your monitor's refresh rate; 30–360 FPS or unlimited from the panel) |
| `timer` | The game clock runs at real speed at any frame rate. Without it game time slows above 60 FPS (0.94x at 240 FPS, 0.70x at 360) and nearly stops above 1024 |
| `aspect` | Experimental: the 3D view uses your screen's proportions instead of the stretched 4:3 lens. The HUD stays in the corners as in the original game |
| `twosided` | Draws the whole fence around the tree outside the asylum; the original leaves out its far half. Off by default (`[twosided] Enabled=1` in `contracts-enhanced.ini`) |
| `scroll` | Moves scrolling textures, such as the rain on the windows of the main menu, the manor and the red-lit shop in Rotterdam, or the smoke over the lamps beside the club's dance floor, which Direct3D draws still. In the main menu, the rain's light on the floor runs at the window's speed. Off by default (`[scroll] Enabled=1`) |
| `menulight` | Gives the main menu's lamp its warm colour, as in the OpenGL renderer, and keeps the blue beam of the lightning. Off by default (`[menulight] Enabled=1`) |
| `smoke` | Gives the slaughterhouse its blue-green smoke and walls, as in the OpenGL renderer, and keeps the glow of its lamps and blue tubes. Off by default (`[smoke] Enabled=1`) |
| `textures` | Keeps soft lights smooth, such as the beam over the club's dance floor, when `HitmanContracts.ini` has a `DisableDXT` line; the original breaks them into steps. Off by default (`[textures] Enabled=1`) |
| `glow` | Keeps light beams and glow as soft at high resolutions as at 640x480; the original breaks them into thin rays. Off by default (`[glow] Enabled=1`) |
| `splash` | Draws the rain's splashes on water as splashes, such as on the river at the start of the manor mission; the original draws round balls. Off by default (`[splash] Enabled=1`) |
| `indoorrain` | Keeps the rain outside: in the original it also falls inside rooms such as the restaurant in Hong Kong. Off by default (`[indoorrain] Enabled=1`) |
| `shadows` | Gives each character's shadow one even darkness; the original darkens it twice on ground made of two layers, such as the cobbles in Rotterdam. Off by default (`[shadows] Enabled=1`) |
| `reticle` | Keeps the cross of the Enforcer rifle's scope visible; in the original anything within about 50 metres hides it. Off by default (`[reticle] Enabled=1`) |

The ten fixes from `twosided` to `reticle` are the **visual fixes**. The installer turns them on together with one option,
selected by default. "Off by default" describes the `contracts-enhanced.ini` of the zip.

![The fence around the tree outside the asylum: the original game draws only its near half, Contracts Enhanced draws all of it](docs/images/fence-before-after.jpg)

*`twosided`, original game on the left, same camera on the right. Brightness raised to make the fence visible.*

![The main menu during a lightning flash: a white lamp and still rain in the original game, a warm lamp and rain running down the window with Contracts Enhanced](docs/images/menu-before-after.gif)

*`menulight`, `scroll` and `glow`, original game on the left, fixes on the right. The lightning flash plays at a quarter of its speed to show the rain moving.*

![The meat truck and the club's dance floor in the slaughterhouse: grey smoke and walls and a stepped light beam in the original game, blue-green smoke and walls and a smooth beam with Contracts Enhanced](docs/images/slaughterhouse-before-after.gif)

*`smoke`, `textures` and `glow` in the truck and over the club's dance floor, original game on the left, same cameras on the right.*

![The river by the manor and the red shop windows in Rotterdam: round balls on the water and still rain on the glass in the original game, small splashes and running rain with Contracts Enhanced](docs/images/river-before-after.gif)

*`splash` on the river and `scroll` on the red shop windows, original game on the left, same cameras on the right. The river's brightness is raised. The Xbox 360 version shows the same balls as the original.*

![A corner of the restaurant in Hong Kong: rain falls in front of the wall and the bench in the original game, and only behind the windows with Contracts Enhanced](docs/images/restaurant-before-after.gif)

*`indoorrain`, original game on the left, same camera on the right. Brightness raised, and each streak of rain stays for half a second so that it can be seen.*

![Agent 47's shadow on a street in Rotterdam: in the original game it turns darker with a hard edge where the cobbles begin, with Contracts Enhanced it is even](docs/images/shadow-before-after.jpg)

*`shadows`, original game on the left, same camera on the right. Brightness raised.*

![A street sign in Hong Kong through the scope of the Enforcer rifle: no cross in the original game, a full cross with Contracts Enhanced](docs/images/scope-before-after.jpg)

*`reticle`, original game on the left, same view on the right. Brightness raised.*

![Two missions at 1920x1080: the original game stretches its 4:3 picture and widens Agent 47, Contracts Enhanced keeps the proportions and shows more at both sides](docs/images/fov-before-after.jpg)

*`aspect` with the field of view raised to 133 %, original game on the left, same cameras on the right. The dashed lines mark where the original view ends. The default, 100 %, keeps the original 67° across.*

A wider field of view or Hor+ also widens what the engine draws: its culling frustum, its level-of-detail angle and
the clip of openings between rooms follow the view, so walls and buildings at the screen edges are not cut off.

Status of each fix and the evidence behind it: [docs/FIXES.md](docs/FIXES.md). Known problems:
[docs/KNOWN_ISSUES.md](docs/KNOWN_ISSUES.md).

## Install (players)

1. Download `ContractsEnhanced-Setup-<version>.exe` from the [Releases](../../releases) page.
2. Run it and choose your language. It explains what it changes, lets you choose the fixes, finds the Steam install
   of Hitman: Contracts by itself (or lets you pick the folder that contains `HitmanContracts.exe`) and copies
   `d3d8.dll` and `contracts-enhanced.ini` there.
3. Start the game as usual and press **F10** in the main menu to choose your resolution, display mode, field of view
   and frame-rate limit. Resolution and display mode apply after restarting the game.

Uninstall from Windows "Installed apps" (Contracts Enhanced), or delete `d3d8.dll`, `contracts-enhanced.ini` and
`contracts-enhanced.log` from the game folder. A manual zip (`ContractsEnhanced-<version>.zip`) is also published;
see [docs/INSTALL.md](docs/INSTALL.md).

No game files are distributed. The engine fixes check the exact game version (SHA-256) and do nothing on an unknown
one.

## FAQ

**How do I play Hitman: Contracts in widescreen without the stretched image?** Install Contracts Enhanced with the
"widescreen proportions" option (or set `[aspect] Enabled=1` in `contracts-enhanced.ini`). The view keeps the
game's normal angle across 16:9 and 16:10 screens; 21:9 ultrawide screens show more at the sides. For more at the
sides on any screen, raise the field of view in the F10 panel.

**How do I play Hitman: Contracts in 1920x1080, 2560x1440 or 4K?** Press F10 in the main menu, pick the resolution
and restart the game. The panel writes the standard `Resolution` line of `HitmanContracts.ini` for you.

**Walls or buildings disappear at the edges of the screen with a wider FOV.** That happens with other FOV tweaks
because the engine still culls with the original angle. Contracts Enhanced widens the engine's culling, level of
detail and the clipping of openings between rooms together with the view.

**Can I change the field of view (FOV)?** Yes, in the F10 panel, from 70 % to 140 %, live. The default,
100 %, is the game's normal angle: 67° across in the first mission. 135 % shows 84°.

**Why does the game run in slow motion at 144 Hz / 240 Hz?** The engine loses a fraction of a clock tick every frame,
so game time falls behind at high frame rates. The `timer` fix keeps the remainder; `framelimit` caps the frame rate
at your monitor's refresh rate.

**Does it work with the GOG or disc version?** Only the Steam version 1.0.0.175 has been tested. On another
`HitmanContracts.exe` the engine fixes detect the difference and stay inactive (safe); the frame-rate limit and the
settings panel still work. `contracts-enhanced.log` in the game folder says what was detected. Reports are welcome
(open an issue with your log).

**Does it work with the OpenGL renderer?** No, only with Direct3D (the game's default).

**Is it safe? Does it touch Steam or the copy protection?** No game file is changed and Steam is not touched;
everything runs in memory and is removed by the uninstaller. The source and the research behind every fix are in this
repository.

## For developers

This is also a reverse-engineering project: every fix is backed by documented evidence (addresses, hashes, tests and
in-game observations). Start at [docs/INDEX.md](docs/INDEX.md) and read [CONTRIBUTING.md](CONTRIBUTING.md). AI coding
agents: [AGENTS.md](AGENTS.md) and the project skills in `.claude/skills/` (same files in `.agents/skills/`).

Requirements: CMake 3.20+, MSVC with x86 tools and a Windows SDK, Python 3.10+ (standard library only), and
Inno Setup 6 for the installer.

```powershell
# Python tools and tests
python -m unittest discover -s tests

# Native proxy (Win32 - the game is 32-bit), with tests
cmake -S . -B build -A Win32
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure

# Release zip and installer (checks the DLL's version, architecture and export first)
python -I tools/package_release.py --iscc "C:\path\to\ISCC.exe"

# Installer artwork (plain shapes and text, no game assets)
powershell -NoProfile -ExecutionPolicy Bypass -File installer/make_art.ps1
```

Pushing a tag `vX.Y.Z` that matches `src/version.h` and a `## X.Y.Z` heading in `CHANGELOG.md` runs the
[release workflow](.github/workflows/build.yml): build, all tests, zip and installer attached to a GitHub release
with the changelog section as release notes and a `SHA256SUMS.txt`.

## Legal

Code and documentation: [MIT License](LICENSE). Not affiliated with IO Interactive, Eidos or Square Enix. Hitman is a
trademark of its owners. You need your own copy of the game. This project does not circumvent or modify the game's
copy protection.
