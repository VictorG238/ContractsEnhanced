# Contracts Enhanced

Compatibility fixes and engine research for the Windows version of *Hitman: Contracts*. The project follows the development and testing workflow of [Hitman 2 Enhanced](https://github.com/VictorG238/Hitman2Enhanced) and targets Contracts' own executable and renderer.

- F10 settings panel with live Direct3D 8 frame pacing presets, monitor refresh, and unlimited.
- Experimental correction for the loss of fractional ticks in the game clock on the supported Steam executable.
- Diagnostics for resolution, projection, and presentation cadence. The tested Steam build already passes custom resolutions through to Direct3D 8.

See the [installation guide](docs/INSTALL.md) to install with the Windows wizard or the manual ZIP, and the [fix catalog](docs/FIXES.md) for verification and remaining work. The wizard lets you choose the fixes on install. The manual ZIP enables the panel and leaves the cap and experimental clock fix off by default.

## Build and test

Use CMake 3.20+, MSVC with x86 tools and a Windows SDK, and Python 3.10+.

```powershell
cmake -S . -B build -A Win32
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
python -m unittest discover -s tests
python -I tools/package_release.py
```

To build the optional installer with an existing Inno Setup 6 installation, run `python -I tools/package_release.py --iscc "C:\path\to\ISCC.exe"` after the Release build.

The [knowledge index](docs/INDEX.md) links to the engine findings, local research tools, and contribution workflow. Code and documentation are MIT-licensed. Hitman: Contracts and its assets belong to their respective rights holders. [License](LICENSE)
