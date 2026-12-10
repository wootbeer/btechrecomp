# Status

## Round 1 — scaffold and first boot (2026-12-09)

Title created with the framework's `tools/new_title.py`. Engine pinned at segagenesisrecomp `48acf69`, recomp-ui at `ff93c64`.

**Static discovery** (default `game.toml`, seeds = reset/V-int/H-int vectors only):

- 481 functions, ~20,800 instructions, ~79 KB of 68000 code. All 68000 code lives in `$000000–$01FFFF`; the rest of the 2 MB is data.
- 0 unsupported instructions, 0 unresolved jump tables.
- Only ~5 `LINK A6` frames: the game is hand-written assembly.

**Linux quick build, headless run** (checked here, not yet on Windows):

- Cold boot → Sega license → SEGA logo → Extreme/Malibu → FASA → intro → title screen: 1,500 frames, 100% native 68000, 0 dispatch misses.
- Scripted Start presses reach the mech/weapon loadout, the mission briefing and the radar/map screen.
- In that run, 1,075 calls fell back to the interpreter (99.6% native). `floor_coverage.toml` lists 53 entries reached by computed dispatch near `$009CD2`–`$00A4D0` and `$005D6C`–`$00F02A`. They are not yet in `game.toml`: each needs checking against a disassembly first (framework principle #16).
- The Z80 sound program runs on the interpreter (no static Z80 catalog yet). Audio was not listened to.

## Round 2 — first Windows run; two dispatch tables (2026-12-09)

**Windows** (user's machine, quick build, Direct3D 11 renderer, XInput pad, 48 kHz audio): the game starts and runs. The console log shows no errors: 99.28% of 68000 instructions native, and the Z80 runs on the interpreter as expected. PowerShell flags the first stderr line (`[gamepad] P1: XInput Controller #1`) as `NativeCommandError`; that is PowerShell wrapping stderr, not a fault.

**Dispatch tables**, read from the disassembly, are in `game/btech_tables.toml` (merged through `discovery_files`):

- Table A, `$00A10A-$00A289`: 192 self-relative word offsets, called from `$009CBA` (`adda.w (a1),a1; jsr (a1)`). 46 targets. The framework's `pcrel16` table format is base-relative, so the targets are listed as seeds.
- Table B, `$006846-$006881`: 32-bit handler addresses per object type, called from `$006820` for the 30 object slots at `$FF0CB6`. 13 targets.

Result: 564 functions (was 481). The same scripted session went from 100,300 interpreted 68000 instructions to 3,724 (99.986% native), with 0 dispatch misses, interior-label misses or unsafe floor runs.

**Remaining fallbacks** (`floor_coverage.toml`): `$008E96`, `$00C91C`, `$00C970`, `$01F752` and their callees. These are callback pointers stored in data records, not code tables:

- `$008E96`: records around `$006FD0`, reached from the screen descriptor whose pointer `$00F63C` stores in `$FFFF4090` (also read by `$009C60`).
- `$00C91C` / `$00C970`: data around `$08A294`.
- `$01F752`: a 7-entry handler table at `$01F03A` (no absolute reference found; probably PC-relative).

Decode those record formats before seeding them.

## Round 3 — SDL3.dll staging on Windows (2026-12-10)

Starting the exe outside a window with MSYS2 on PATH failed with "Failed loading SDL3 library." and then 0xc0000142. MSYS2's SDL2 package is now sdl2-compat: its `SDL2.dll` loads `SDL3.dll` at run time. The engine stages DLLs from the exe's imports, so it never copied `SDL3.dll`. `CMakeLists.txt` now copies `SDL3.dll` and its dependencies next to the exe whenever MinGW provides one. Not yet confirmed on Windows.

## Round 4 — screen filters (2026-12-10)

Screen filters like btgarecomp's: **CRT** (Timothy Lottes' crt-lottes, flat), **Scanlines**, **LCD** (lcd3x), and **Bloom**, in the Esc menu under Video and saved to `video-filters.ini` next to the exe.

- The engine draws through SDL_Renderer, which has no custom shaders, so the filters run on the CPU (`src/screen_filter.c`) at an integer scale of the game picture (2x-5x, from the window size) and are drawn with linear scaling. Scanlines and LCD are table lookups. CRT is a vectorized three-tap pass across and down. Bloom blurs at the game's resolution and is added before filtering, so the glow takes the scanlines and mask too. Up to three worker threads; the file builds at `-O3` in every profile.
- Engine hook: `lib-patches/segagenesisrecomp/0001-screen-filters.patch` (present path, Esc menu items, settings), applied at configure time by `cmake/ApplyLibPatches.cmake`, as btgarecomp does. The Esc menu itself is drawn unfiltered.
- Measured here at 1280x896 (4x), with 4 cores and 2 workers, including SDL's software texture copy: Scanlines/LCD ~2.5 ms, CRT ~4.7 ms, CRT+Bloom ~7 ms per frame.
- The engine's release packager checks that submodules are clean. A patched engine checkout is not clean, so release packaging will need the patch upstreamed or a fork.

## Round 5 — cheats (2026-12-10)

An Esc menu **Cheats** section with the published Game Genie and Action Replay codes, saved to `cheats.ini`, plus your own codes in `cheats.txt`. See [docs/CHEATS.md](docs/CHEATS.md).

- Game Genie codes on data (ammo limits, Danger overheating) patch the ROM image (`g_rom`) after reset.
- Game Genie codes on 68000 code are rebuilt as `game_hook` sites in `game.toml` (14 sites). The hook before the skipped instruction saves the word it writes and the hook after puts it back, so the effect matches the real patch. Infinite ammo only skips the decrement on the path through the patched BNE ($1E934), as the real code does.
- Action Replay codes write RAM every frame.
- Runner change: `lib-patches/segagenesisrecomp/0002-title-menu.patch` lets the title add Esc menu rows (`src/title_ui.h`).
- Checked headless against a baseline run: infinite ammo (no decrement while firing), starting lives 9 and 1, the ammo flag, the Action Replay writes, and the four starting-mission values (they load the desert, arctic, jungle and swamp missions). The damage, overheat, mines and infinite-lives hooks build and run but weren't triggered in the scripted run.
- `C3BT-AA5A` patches $004360, which isn't a lives routine in this ROM; it is left out.

## Round 6 — modern controls (2026-12-10)

Dual-stick and mouse + WASD options in the Esc menu under Controls (`controls.ini`). See [docs/CONTROLS.md](docs/CONTROLS.md).

- Reverse engineering: the player struct is at `$FFD264` (a3; the second mech's struct is `$FFD4DA`). `+$112` is the 8-way leg direction, `+$208` the torso angle, `+$20A` its target, `+$174` the turn rate, `+$222` the stored d-pad used while B is held. `$D4B8` runs the legs, `$1D896` the torso aim, `$1DF3E` turns the torso. The camera is `$FFCA86`/`$FFCA88`, and world pixels are 1:1 on screen; game angles are atan2(dx, 2*dy).
- Hooks at `$1D908` (set the torso target) and `$DC16` (legs follow the d-pad while aiming).
- Runner change: `lib-patches/segagenesisrecomp/0003-title-input.patch` routes player input through `title_input_filter`, so the title can add WASD and mouse buttons.
- `src/title_ui.c` joins the Controls and Cheats menu rows.
- Checked under Xvfb with xdotool: with the cursor down-left the torso target matched the angle computed from the camera and position; holding S with the cursor up-right walked the legs down while the torso stayed aimed up-right. The right-stick read itself isn't tested here (no controller in the container); it uses the same aiming path.

## Round 7 — launcher options in the Esc menu (2026-12-10)

The in-game menu opens with Esc (F1-F9 pick save-state slots). It now has an **Input** section with the launcher's player 1 settings: device, pad type, deadzone, and press-to-rebind rows for every key and pad button (sub-pages Keyboard keys / Gamepad buttons), plus a reset. **Video** gained Integer scaling and Skip the launcher.

- `src/input_ui.c`; the runner patch 0002 now also routes ACTION rows (`title_ui_action`) and every window event (`title_ui_event`) to the title, so a rebind can take the next key or pad press, and the pad can move through the menu (the stock menu reads only the keyboard and pointer).
- The menu saves only on value changes, so a finished rebind saves `settings.ini` itself (`app_config_save`).
- Tested under Xvfb: the Input section and Keyboard keys page show, rebinding A to J updates the row and settings.ini. Pad navigation and pad rebinding aren't tested here (no controller).

## Round 8 — portable mode, command line, Add to Steam (2026-12-10)

See [docs/COMMAND_LINE.md](docs/COMMAND_LINE.md).

- **Portable by default** (`src/portable.c`). With `portable.txt` in the game's folder, settings and saves stay in the game's folder. The first run writes `portable.txt` unless a profile folder already exists. Without `portable.txt`, they go to `%LOCALAPPDATA%\btechrecomp` or `~/.config/btechrecomp`. Tested both ways with a scratch HOME.
- **Command line** (`src/cli.c`). `--<id>=<value>` works for every runner setting, every Esc-menu row and every player-1 binding. Also `--rom`, `--play`, `--fullscreen`/`--windowed`, `--list-settings` and `--add-to-steam`. Tested: choice names and numbers, out-of-range values (rejected), unknown options (warned), bindings saved to settings.ini.
- **Add to Steam** (`src/steam_shortcut.cpp`, adapted from btgarecomp). It writes the shortcut into every account's `shortcuts.vdf`, with artwork from the player's own `steam_cover`/`steam_banner` files or from SteamGridDB addresses. No art ships in the repo. Tested against a scratch Steam folder: one entry, which is updated in place on a second run, valid binary VDF, and three grid pictures from local files. The SteamGridDB addresses (`kArtUrls`) are still empty.
- The runner patch 0002 now also routes the portable data folder and the command line to the title (`title_data_dir`, `title_cli_arg`, `title_cli_apply`).

## Next

1. Windows build and play-test by hand. Check the music and sound effects, controls and the first mission against a trusted emulator.
2. Find the dispatch tables behind the floor-coverage entries (likely the menu/screen state handlers) and declare them in `game.toml` as `[[jump_table]]` or discovery files.
3. Reach actual mission gameplay and repeat the miss loop.
4. Z80 static recompilation of the sound driver.
5. Start a labeled disassembly (`docs/DISASSEMBLIES.md` in the framework) to name RAM and routines.
