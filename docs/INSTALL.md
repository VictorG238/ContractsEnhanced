# Install Contracts Enhanced

The initial target is the Windows Steam release of Hitman: Contracts (app `247430`, build `172034`, executable `1.0.0.175`). The timer checks the executable SHA-256 `189f8ce2e40603db1387266e960fcf102c479ad4de83d31b1cbfe3647b6cd702` before applying.

## Installer

1. Exit the game and run `ContractsEnhanced-Setup-0.2.1.exe`.
2. Confirm the detected Steam folder, or browse to the folder containing `HitmanContracts.exe`. Setup checks the executable hash and preserves any `d3d8.dll` from another mod.
3. Select the fixes you want to test. For a fresh configuration the installer selects the F10 settings panel, the frame limiter at the monitor refresh rate and the game clock fix. The experimental widescreen proportions are off by default.
4. Start the game through Steam. Use the Windows Apps settings to uninstall Contracts Enhanced. The uninstaller removes the mod DLL and leaves your `contracts-enhanced.ini` and any diagnostic log. On reinstall, fix checkboxes update the `Enabled` keys and preserve other settings such as `MaxFps`.

## Manual ZIP installation

1. Exit the game. Open its install folder using Steam's **Browse local files**.
2. Copy `d3d8.dll` and `contracts-enhanced.ini` next to `HitmanContracts.exe`. If a `d3d8.dll` is present, it belongs to the current setup and must be preserved. Contracts Enhanced does not chain-load another local Direct3D 8 wrapper.
3. Open `contracts-enhanced.ini`, enable the features you want, then start the game normally. To undo the installation, remove the two files added in step 2 and the optional `contracts-enhanced.log`.

| Section and key | Values |
|---|---|
| `[framelimit] Enabled` | `1` enables the Direct3D 8 frame cap, `0` leaves the native cadence. |
| `[framelimit] MaxFps` | `0` by default: the monitor refresh rate, with a 60 FPS fallback. Use `-1` for unlimited or a positive fixed value clamped to 15–1000. Invalid values use 60. |
| `[settings] Enabled` | `1` enables the in-game panel. Set this key when manually upgrading an old INI. |
| `[timer] Enabled` | `1` (default) keeps game time at real speed above 60 FPS on the exact supported build, `0` uses the native truncating clock. |
| `[log] Level` | `0` silent, `1` setup and fix status, `2` adds projection and frame cadence diagnostics. |

Press **F10** in the active game window to open the panel. Use the mouse or arrow keys and Enter. F10 or Escape closes it. The FPS row offers monitor refresh, 30, 60, 75, 90, 120, 144, 165, 240, 360 and unlimited. Changes apply immediately and are saved to the mod INI. Restore defaults selects the monitor refresh rate. The game continues running while the panel is open.

Version 0.2.1 restores the native main-menu framing and ignores any `[menuscale]` entries retained from 0.2.0. Upgrading requires no manual INI changes.

Restart the game after editing the file by hand. A cap applies after successful presentations and leaves the game's existing VSync and display mode settings in effect. A lower ceiling in the game or driver still applies. This release verifies the Direct3D 8 path. OpenGL and coexistence with other injectors remain unverified.

For custom sizes use the original `Resolution <width>x<height>` setting in `HitmanContracts.ini`. Add a separate `Window` line for windowed mode. Fullscreen modes are subject to driver support. Keep a copy of the original INI if changing it. Wider modes currently retain the game's original framing and interface layout.
