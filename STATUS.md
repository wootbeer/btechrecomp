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

## Next

1. Windows build and play-test by hand. Check the music and sound effects, controls and the first mission against a trusted emulator.
2. Find the dispatch tables behind the floor-coverage entries (likely the menu/screen state handlers) and declare them in `game.toml` as `[[jump_table]]` or discovery files.
3. Reach actual mission gameplay and repeat the miss loop.
4. Z80 static recompilation of the sound driver.
5. Start a labeled disassembly (`docs/DISASSEMBLIES.md` in the framework) to name RAM and routines.
