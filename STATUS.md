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

## Round 9 — all fallbacks resolved; static Z80 sound driver (2026-12-10)

**68000: 100% native.** The remaining floor-coverage entries were callback pointers in four structures, now decoded and seeded in `game/btech_tables.toml`:

- **Table C**, `$0035CA`: effect handlers (index `$34(a0)`, dispatch at `$0035A4`).
- **Table D**, `$01F03A`: 7 handlers (index `$58(a5)`, dispatch at `$01F01C`).
- **Enemy callbacks** at struct fields `$BA`/`$BE`, called at `$01ED24`, `$01ED98` and `$01EE08`. They are filled by the init lists that `$00CEA0` interprets: (offset, value) pairs, where offset 1 includes a sub-list, a negative offset ends the list, and offsets ≥ `$A2` store a long. Every list in `$089E00`-`$08B400` was parsed; the `$BA`/`$BE` values are the 10 seeds.
- **Mission records**: `$006F6A` and `$006F7E` hold the record pointers, and the chosen record is stored in `$FFFF4090`. Each record has callbacks at `+$42`/`+$46`/`+$4A`.

Every seed was checked with a disassembler as a real code start. `$003420` and `$008E96` are bare `rts` no-op callbacks.

Results:
- 586 functions (was 564).
- The five-mission scripted run on the old build found 13 top-level floor entries, all covered by the seeds.
- On the new build, mission 1 for 8,351 frames: 0 floor runs, 0 dispatch/interior/unsafe misses.

**Z80: 100% native.** `game/z80.json` is the engine's extraction recipe. It reads both uploaded programs straight from the unchanged ROM:

- The boot Z80 initializer (`$0002C4`, `$26` bytes; copied by `moveq #$25` at `$00024E`), plus its self-written `jp (hl)` spin at `$0000`.
- The sound driver, `$000484`-`$001D09` (`$1886` bytes, copied to Z80 `$0000` by `$001D98`), plus its two self-written variants at `$02B7` (`ret`, and `exx; ex af,af'`; the driver saves and restores the original `jr`).

The build compiles 27,772 guarded instruction bodies with no unsupported candidates. The first build with only the driver image left 2.46M fallback steps at 9 PCs; with the variants it is 0.

Checks:
- **Native Z80 vs interpreted Z80, same 68000 code:** full WAV byte-identical over a scripted run into mission 1.
- **Old 68000 build vs new:** RAM identical through the title, menus and briefing. RAM differs once the mission starts and the 13 callbacks stop going through the interpreter, because the interpreter and native code count cycles differently. The engine's all-interpreter LLE build differs from both HLE builds from the first dump, so it can't serve as a frame-exact reference. The mission plays normally (screenshot check).

## Round 10 — logs, Steam Deck, Android, and a bug review (2026-12-10)

- **Logs** are in `logs/` in the game folder: `btech-console.log` (all console output), `last_error.log` (crash; it was relative to the working directory) and the feedback replay. They fall back to the settings folder when the game's folder can't be written.
- **Steam Deck:** the first run starts borderless fullscreen (`SteamDeck=1`). Add to Steam refuses to close Steam in Game Mode (gamescope) or when the game was started from Steam. Art downloads run the system curl/wget without the AppImage's bundled library path. A Deck needs a glibc at least as new as the build host's; see `docs/COMMAND_LINE.md`. Not tested on a real Deck.
- **Android:** no `portable.txt`; logs go in the app folder; no Add to Steam row. The CPU screen filters need no GL. Only a syntax check with `__ANDROID__` (no NDK here).
- **macOS:** Add to Steam looks in `~/Library/Application Support/Steam`.
- **Windows non-ASCII paths:** already covered by recomp-ui's UTF-8 code-page manifest on the exe (Windows 10 1903+).

A review of every title-added file found these, all fixed:

- **Add to Steam**
  - Flatpak Steam's pid wasn't checked, so the shortcut could be written while Steam ran and then lost. It now checks both pid files and that the pid is still Steam.
  - The worker thread was detached; quitting mid-job could skip reopening Steam or crash at exit. It is now joined at exit, with state that is never destroyed.
  - Re-adding wiped the player's launch options and collections. Now only the fields that identify this copy are updated, and a new entry gets a key past the highest existing one.
  - An odd TMPDIR quote no longer breaks the download.
- **cheats.txt**
  - A ROM code could stay applied after "Codes from cheats.txt" was turned off, because reloading forgot the patches already applied. Fixed.
  - Parsing: a UTF-8 BOM is skipped, over-long lines are dropped, and text after the 8th Game Genie letter is rejected.
- **Esc menu Input rows** showed default bindings when built before settings.ini loaded; they are now refreshed while the menu draws.
- **Gamepad rebinding with only a pad** (Steam Deck): a pad button cancels a key capture, and a pad capture cancels itself after 5 seconds.
- **Mouse and stick aim**
  - Mouse + WASD's crosshair now shows from the first frame.
  - The right stick reads only player 1's own pad, via the runner's new `gamepad_player_instance` in patch 0003.
  - Mouse aim allows for a wider (widescreen) canvas.
- **Command line**
  - A number picks the choice it names ("3" lives) before a position.
  - An empty value is rejected.
  - A ROM path after a bare switch is no longer taken as its value.
  - `-h` works.
- **Saves:** cheats.ini, controls.ini and video-filters.ini are written to a `.tmp` file and renamed over the old one (`src/save_file.h`).
- **Portable mode:** an AppImage now honours `portable.txt` next to the `.AppImage` file. Only Flatpak is treated as read-only.

## Round 11 — Operation REVIVAL (hack #4240) as a mod (2026-12-10)

- **Operation REVIVAL v1.2** runs from the player's own `.ips` file, applied in memory at reset (`src/revival.c`, Esc menu → Mods, `--mods.revival`, saved in `mods.ini`). See [docs/MODS.md](docs/MODS.md).
  - The patch's 86 records change data, text and graphics only, plus two code words. Those two are the existing Keep gun and No bump damage Game Genie codes, so they reuse the same hooks.
  - The Z80 sound driver is untouched. A build made straight from the patched ROM finds the same 586 functions.
  - Check: a scripted 12-checkpoint run gives RAM and screenshots identical to that patched-ROM build.
- **Bug found and fixed: ROM cheats never applied.** The runner never calls `GameSpec.on_post_reset`, so the max-ammo cheats and cheats.txt ROM codes did nothing. A game hook at the reset entry (`0x000200`, game.toml) now runs the post-reset work at power-on and every reset. In order:
  1. take out the cheat patches
  2. apply or remove REVIVAL
  3. put the cheats back

  Checked: with "Machine gun holds 999" on, the machine gun now starts at 999 instead of 350.

## Round 12 — About/Credits, Reset game, and a second gap check (2026-12-11)

- **About and credits:**
  - The launcher's Credits page now has text; the runner never passed any before.
  - New Esc menu row **System > About: by wootbeer**, which opens https://github.com/wootbeer.
  - New README "Credits" section.
- **System > Reset game:** restores the engine's power-on snapshot (the one a netplay rematch uses). Checked: 300 frames after a reset, RAM and the screenshot match a fresh start byte for byte, and REVIVAL is put back. "Reset to apply" for mods now works without restarting.
- **REVIVAL state follows loaded states:**
  - Rewind and the power-on snapshot carry it through `GameSpec.rb_state_save/load`.
  - Save-state files end with a `BTMODS1` marker; older files still load.
  - Loading a state made with REVIVAL on, while it is off, puts the hack's data back. If the patch file is missing, the log says so.
- **Netplay guard:** online play is refused while cheats or REVIVAL are on. Torso aim is ignored during a match and while watching a replay. Netplay is not built into this title yet.
- **Gap-check fixes:**
  - **Cheats:**
    - A cheats.txt code on the same word as a menu cheat broke the saved original. Patches are now undone last in, first out.
    - Rows that cheats.txt codes turn on are no longer saved, and they go away with "Codes from cheats.txt".
    - cheats.txt is also read from next to the game.
    - Stricter Action Replay parsing.
  - **Input:**
    - The 5-second pad-capture timeout now runs every frame. It never fired on the Gamepad page before.
    - A key or button already in use is swapped.
    - F1–F12, Esc and Android Back can't be bound.
    - Delete clears a binding, so Backspace (Mode) can be bound again.
    - Only player 1's pad binds.
    - The deadzone minimum is 5%.
    - Back + Start opens the Esc menu from a controller.
    - WASD respects player 1's device and keys that are already bound.
  - **Screen filters:** the texture is remade after a GPU device reset. The menu says filters are off above 1x internal resolution.
  - **Build:** the configure step re-patched and reset the submodule on every run, because of a per-patch reverse check. It now compares a fingerprint of the tree.
  - **Portable mode:** a game started by Flatpak Steam is no longer treated as a Flatpak build. A macOS `.app` keeps its files out of the bundle.
  - **Add to Steam:**
    - Tarball builds are added through `run.sh`.
    - macOS finds its own program file.
    - The first `shortcuts.vdf` backup is kept.
    - Downloads run curl/wget without a shell, in a `mkdtemp` folder; a TMPDIR with `$(...)` could run commands before.
    - An unreadable file is never overwritten.
    - One bad account no longer stops the others.
    - An existing entry keeps its Steam id.
    - A Flatpak Steam process is found by name.
    - The worker catches exceptions.
- **Torso aim in bug-report replays:** the right-stick or mouse aim is worked out once per tick, when input is collected, and stored in `GenesisSimInput.title_aim`. That field uses the struct's 2 padding bytes, so the size stays 20 and snapshots are unchanged. The replay writes it as an 18th column on each `I` row (patch 0003); rows without the column still load.
  - Checked: with the torso swung around every 40 frames, all 3866 frames of a recorded replay matched on playback. With the column stripped from a copy, it diverged at frame 40, the first aimed frame. An old-style replay with no aim column played all 901 frames.
  - Playing a replay back needs a non-portable data folder, for example `GENESIS_USER_DIR=/some/dir BattleTechRecomp --rom <rom> --replay-diagnostic <file>`.
- **Not fixed (noted):** filters are skipped on high-refresh fallback frames (fixed in round 13).

## Round 13 — Steam Deck package, filter fix, labeled disassembly (2026-12-11)

- **Steam Deck / Linux package:** `tools/build_deck.sh <rom>` builds inside the Steam Runtime "sniper" SDK (Docker) and writes `BattleTechRecomp-linux-x86_64.tar.gz`. The tarball bundles SDL and its other libraries in `lib/`; graphics, audio and system libraries come from the machine. The highest glibc symbol it needs is 2.30.
  - Checked: the tarball ran on a current Arch Linux (glibc 2.44, the SteamOS base) and showed the opening screen. A from-scratch `build_deck.sh` run also passed.
- **Screen filters** now also apply to the plain frames the high-refresh mode shows when it has no in-between frame. BattleTech never makes in-between frames, so this changes nothing visible here.
- **Labeled disassembly:** [docs/DISASSEMBLY.md](docs/DISASSEMBLY.md) maps the program flow, mission end codes, about 70 RAM variables and the mech/object structs. [game/annotations.csv](game/annotations.csv) names 224 routines (80 confirmed, 135 likely, 9 guesses).
  - The generated C now carries these names as comments; 223 of the 224 appear (the other is a loop label inside a function).
  - `tools/m68dis.py` is the disassembler used.

## Round 14 — every mission and ending runs native (2026-12-12)

- **Coverage sweep:** `tools/coverage_sweep.py <game folder> <rom>` plays the whole game headless at turbo speed and checks the logs. Missions are ended by writing the end-of-mission variables, so it tests code paths, not difficulty. It covers:
  - all five missions won in a row, through each debrief and password to the ending credits and back to the title;
  - mission 1 lost each of the four ways (destroyed on the last life, Star Captain, timer, bomb), each with its cutscene and failure text;
  - a two-player game won;
  - the password screen, with `STJNNN` entered, starting mission 2.
  - Result: all seven runs had 0 interpreted 68000 and Z80 instructions and 0 floor runs. `floor_coverage.toml` stays empty.
- **Missions mapped to planets:** Alshain (grassland), Rasalhague (desert, timer), Ridderkerk (arctic, ice), Avon (jungle, bomb), then a swamp mission. The table is in [docs/DISASSEMBLY.md](docs/DISASSEMBLY.md). The "Starting mission" cheat now shows these names (`--cheats.start_mission=2` still works).
- The two-player mode is co-op in one mech: one player drives and the other aims.

## Round 15 — second disassembly pass; one more recompilation gap fixed (2026-12-12)

- **Disassembly:** [game/annotations.csv](game/annotations.csv) now names 482 routines (98 confirmed, 338 likely, 46 guesses), up from 224. Of the 608 recompiled functions, 146 small menu, intro and armory helpers are still unnamed.
  - Named in this pass:
    - every handler in the map-object table and the effect table;
    - the seven enemy behaviours (proximity, jumping, thunder and booby-trap mines, fast vehicles and others) and the enemy callbacks;
    - the objective-building handlers.
  - Open questions answered: `$FFF3EC` is a switch nothing sets, `$00E2EA` is the walk cycle, and end code 4 means the Rasalhague assembly plant was destroyed too early.
- **Gap fixed: objective buildings.** When an objective building (radar site, hangar, pyramid and so on) is destroyed, the game calls a per-mission handler through a pointer table at `$00AA28`. None of those 19 handlers had been recompiled, so they ran in the interpreter. The game still played correctly, which is why nothing looked wrong. The coverage sweep missed this because it ends missions by writing RAM.
  - The handlers are now seeds in `game/btech_tables.toml`.
  - Destroying radar dish 48 in the first mission is now fully native, with the same result as before.
  - Every other indirect jump in the code was checked, and no other target is missing.

## Round 16 — every function named (2026-12-12)

- **Disassembly, third pass:** all 631 recompiled functions now have names. [game/annotations.csv](game/annotations.csv) has 632 labels (122 confirmed, 457 likely, 53 guesses).
  - The pass ran in rounds. Each round listed every unnamed function's named callers, named callees and named RAM, so earlier names identified the rest; it stopped when a round found nothing new.
  - Named in this pass:
    - intro scenes, briefing typewriter, armory cursor and weapon panel, pause radar, ending scroll;
    - map unpacking, fires and rubble, ammo pickups, mech sprites and auto-aim;
    - about 30 small fragments (shared exits and extra entry points).
  - `$009D40` is `SpawnStarCaptain`. A few older labels were corrected:
    - `ScatterMapDebris` is now `ExplodeSteppedCell`;
    - `PauseStatusPage` is now `PauseDrawPage`;
    - `WaitStartPress` turns out to be called by the pause screen.
  - Two bugs in the original game, not the recompilation:
    - `PaletteFlashFade` writes each colour one slot too far;
    - `MechJumpJets` clears a register before testing it, so its take-off branch never runs.
  - Checked: every label sits on a recompiled instruction, and names and addresses are unique. All 631 function names appear in the generated C.

## Round 17 — optional bug fix; easy guesses checked (2026-12-12)

- **Esc > Fixes:** a new section of optional fixes for bugs in the original game, off by default (`fixes.ini`, or `--fixes.palette_flash=on`). The first fixes the red flash (Rasalhague assembly plant destroyed too early). The original writes each colour into the next slot and corrupts the palette it fades back to.
  - Checked by A/B palette dumps: with the fix all 64 colours flash and fade back cleanly. With it off, nothing changes from the cartridge.
  - A fix that is on turns off online play, like cheats.
- **Jump jets** are not offered as a fix. The routine never reads a button and no mech ever gets jet fuel, so it is a cut feature.
- **Easy guesses:** 11 checked, by one short run or by reading the code. Labels: 127 confirmed, 463 likely, 42 guesses.
  - Two notes were wrong and are corrected. `MechTurnAllowed` is now `MechDirectionHeld`.
  - The remaining guesses need real digging (AI pathing, map building numbering, mech poses) and are left as they are.

## Round 18 — Android, state buttons, cleanup (2026-12-12)

- **Android** builds on Windows with `build_android.ps1` and runs. Start screen with Play and Open launcher; touch controls that hide when a controller is used, with Turbo and Rewind; the in-game menu scrolls by swipe (on a phone it showed only the first 5 sections); "BT" icon; an original cover in `boxart.png`.
- **State buttons:** save, load and rewind can be bound in game (Input > State buttons). Save and load start unbound so LB/RB are free.
- **Cleanup:** shorter comments, dead code removed, a 32-bit overflow in the right-stick deadzone check on Windows fixed. README, CHANGELOG and .gitignore written for the first release.

## Next

1. Play-test on Windows by hand: music and sound effects, controls and difficulty against a trusted emulator.
2. A real Steam Deck test of the Linux tarball.
3. Phone test: swipe scrolling, rebinding, dual-stick aim, Turbo, Rewind and the state buttons.
4. Disassembly: firm up the remaining guesses (see the open questions in [docs/DISASSEMBLY.md](docs/DISASSEMBLY.md)).
