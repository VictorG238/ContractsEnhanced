# Function and address registry

All addresses below belong to `HitmanContracts.exe` Steam 1.0.0.175, SHA-256 `189f8ce2e40603db1387266e960fcf102c479ad4de83d31b1cbfe3647b6cd702`. Unless marked RVA, addresses are preferred image VAs at base `0x400000`. Names in the purpose column are analyst labels unless marked as exports. Entries record static evidence, with runtime agreement called out separately.

| VA or RVA | Purpose | Evidence |
|---|---|---|
| RVA `0x39457c` | Engine system pointer | Export `g_pSysInterface`. Clock and delta at object offsets `+0x28` and `+0x2c`. Runtime pointer sampling agrees. |
| `0x41d86b`, `0x75b058` | Resolution INI lookup | String reference and option lookup via system vtable `+0x54`. Width and height written at object `+0x71` and `+0x75`. REA `ev_3162d41338fd9e14dc52066f8853125bfb4e62e608a5dd8b99c6b0a9a1f7dfe9`. |
| `0x6d1380` | Window setup | Shared D3D8/OpenGL function. `74 18` at `0x6d1483` selects the configured fullscreen rectangle. The windowed branch queries `GetClientRect`. |
| `0x70d464`, `0x63b3d8` | `Direct3DCreate8` IAT entry and import thunk | Thunk bytes `FF 25 64 D4 70 00`. REA `ev_86a2db2ae956e4db5453be56778b6520cac9b1b7b643369320b78c80e294057f`. |
| `0x5e381e` | D3D8 setup call | `E8 B5 7B 05 00` calls the thunk. Return RVA `0x1e3823` observed in live games. |
| `0x5e3bf8`, `0x5e3c03`, `0x5e3e68` | Device dimensions and creation | Copies `[sys+0x71/+0x75]` into the presentation parameters. `CreateDevice` is renderer COM slot 15. Return RVA `0x1e3e6b` and exact dimensions confirmed in the game. |
| `0x5e6fc9` | Device `Present` call | Direct3D 8 slot 15 with zero optional arguments. Native caller retains its lost-device handling. |
| `0x5e6780`, `0x5e67c0` | Submit a projection matrix | Matrix cache wrapper and `SetTransform(3, ...)` call. Return RVA `0x1e67c6` observed for full-size and offscreen projections. |
| `0x5e3090`, `0x5e68e0` | Construct a frustum and submit it | The latter is renderer vtable slot `+0x13c`, with callers that include effect passes. |
| `0x794614`, `0x436ce0`, `0x437860` | Camera class info, scene initializer, normalized viewport setter | Exported `ZCAMERA` class info and verified vtable calls. The viewport setter copies four floats to object offsets `+0x16c..+0x178`. |
| `0x75ba40`, `0x75bbb0` | Camera schema and `WideScreen` key | The two code references to the key are in camera init at `0x436ed1` / `0x436f6b`. REA `ev_4394dafcf7e05ce5c2dc983ca8973b12895f6c155c1fd5253ec490e570a59118`, `ev_21d42c6f09daa36fb7190be5d3a279ee966e037a674380940ad6e9d90cc8b7d8`. |
| `0x623a81`, `0x5e64c0`, `0x6cec10` | Camera FOV packet, perspective builder and renderer aspect factor | Camera `+0x58` feeds packet `+0x104`. Renderer vtable `+0xe4` returns `0.75 × width / height` in the ordinary branch. [EXP-002](experiments/EXP-002_camera_aspect/README.md) |
| `0x4c19da`, `0x4c19f2`, `0x6c0172` | Main camera updates and frustum setup | Owned camera receives its aspect and FOV through native methods. World rendering feeds those values to camera slot `+0x184`. [EXP-002](experiments/EXP-002_camera_aspect/README.md) |
| `0x56ef60`, `0x560e70` | Main menu placement and in-game map coordinates | Main menu centers a 640×480 layout. The map uses independent `800/width` and `600/height` transforms. [UI evidence](FIXES.md#ui-layout-evidence) |
| `0x56f210`, `0x56f252`, `0x612790` | Main-menu state and native bool getter | `InsideMainMenu` is set and cleared through the embedded GlobalCom object. Native getter slot `+0x90` takes the key and a pointer to the bool. [EXP-002](experiments/EXP-002_camera_aspect/README.md#main-menu-render-and-pointer-paths) |
| `0x4b7820`, `0x71ce08`, `0x4b7980` | Main UI mouse update, `ZWINDOWS` setter slot and target | `ff 92 f0 01 00 00` at `0x4b78c9` supplies the current pointer position plus the sensitivity-adjusted raw delta. The setter updates `[windows+0x5c/+0x60]`, repositions the pointer and runs hit tests. [EXP-002](experiments/EXP-002_camera_aspect/README.md#main-menu-render-and-pointer-paths) |
| `0x4f1fa0`, `0x4f20ad`, `0x4f2740` | Mode-3 scope camera | Native non-controller branch consumes position deltas. Viewport setup requests full height. [Keyhole evidence](FIXES.md#keyhole-evidence) |
| `0x41e1f0`, `0x41e26d` | Timer update and QPC call | QPC through IAT `0x70d0c4`. Other observed call references at `0x41e547` and `0x41e601`. REA `ev_175e729835d7003c813b63360213a593ec9aef9cf74680cff24f067988a71453`. Ghidra did not define the update at its entry. LLVM instructions establish the body below. |
| `0x41e351`, `0x41e35f`, `0x5fc8e0` | Timer conversion context, `_ftol` call, and CRT target | `D8 8E 51 19 00 00 D9 05 08 E8 70 00 D8 C9 E8 7C E5 1D 00 8B 4E 28 03 C8 89 4E 28 D9 5E 2C`. The original target sets round-toward-zero, converts and pops ST(0), and restores x87 control word. |
| `0x41e4b0` | Timer reset path | Clears clock and smoothing state. The timer retains the native float delta and uses the integer clock to detect discontinuities. |

Reproduce with the repository PE inspector and bounded `llvm-objdump -d --x86-asm-syntax=intel --start-address=<VA> --stop-address=<VA> HitmanContracts.exe` runs. For example, `0x41e1f0..0x41e3d0` covers the timer update and `0x5fc8e0..0x5fc907` covers its CRT target. REA Evidence IDs refer to the session that produced them.
