# btechrecomp

A static recompilation of **BattleTech: A Game of Armored Combat** (Sega Genesis, Extreme Entertainment Group, 1994) to native C, built on the [segagenesisrecomp](https://github.com/mstan/segagenesisrecomp) framework.

This is an unofficial fan project. No game data is included; you need your own copy of the cartridge.

## Features

- **Screen filters**: CRT, Scanlines, LCD, and Bloom (Esc menu → Video)
- **Rebind controls in game**: keys, pad buttons, device, pad type and deadzone (Esc menu → Input)
- **Modern controls**: dual-stick (left stick walks the legs, right stick aims the torso) or WASD + mouse aim (Esc menu → Controls; see [docs/CONTROLS.md](docs/CONTROLS.md))
- **Cheats**: the published Game Genie and Action Replay codes, plus your own in `cheats.txt` (Esc menu → Cheats; see [docs/CHEATS.md](docs/CHEATS.md))
- **Operation REVIVAL**: play hack #4240 from its `.ips` file on your normal ROM (Esc menu → Mods; see [docs/MODS.md](docs/MODS.md))

## Supported ROM

| | |
|---|---|
| Release | BattleTech: A Game of Armored Combat (USA), serial `GM T-22066 -00` |
| Size | 2,097,152 bytes (raw `.bin`/`.md`, not interleaved `.smd`) |
| CRC32 | `409E5D14` |
| SHA-1 | `ee22ae12053928b652f9b9f513499181b01c8429` |

## Building (Windows)

Install Git, Python 3.11+, and MSYS2 with the MinGW64 GCC/G++, CMake, Ninja and SDL2 packages, with the MinGW64 `bin` directory on `PATH`.

```powershell
git clone --recurse-submodules https://github.com/wootbeer/btechrecomp.git C:\dev\btechrecomp
cd C:\dev\btechrecomp
python segagenesisrecomp/tools/build_title.py --title . --rom "C:\path\to\BattleTech.bin" --build-dir ..\build\btech
```

Or, from any drive (the framework's script refuses build folders on C:):

```powershell
.\build.ps1 -Rom C:\dev\battletech.md
```

`build.ps1` puts `C:\msys64\mingw64\bin` on PATH, checks the tools and builds to `..\build\btech`.

The program is `..\build\btech\bin\BattleTechRecomp.exe`. Linux works the same way with GCC/Clang, SDL2 and OpenGL development packages. For a Linux / Steam Deck release, run `tools/build_deck.sh <rom>` instead (Docker; see [docs/COMMAND_LINE.md](docs/COMMAND_LINE.md#steam-deck)). The build is incremental: run the same command again after changes. See [segagenesisrecomp/docs/BUILDING.md](https://github.com/mstan/segagenesisrecomp/blob/main/docs/BUILDING.md) for profiles and packaging.

Generated C goes in the build directory and is never committed. The ROM is read, never copied into the tree.

## Layout

| Path | What |
|---|---|
| `title.json` | Program identity, ROM checksums, sources |
| `game/game.toml` | Recompiler configuration: function seeds, jump tables, RAM layout |
| `game/btech_tables.toml` | Dispatch tables and callback seeds read from the disassembly |
| `game/z80.json` | Z80 sound driver extraction recipe (statically recompiled) |
| `game/btech_spec.c` | Game hooks (`g_game_spec`) |
| `segagenesisrecomp/` | Pinned framework (submodule) |
| `recomp-ui/` | Pinned launcher/menu UI (submodule) |

See [docs/COMMAND_LINE.md](docs/COMMAND_LINE.md) for command-line options, portable mode and Add to Steam, [docs/DISASSEMBLY.md](docs/DISASSEMBLY.md) for a labeled map of the game's code and RAM, and [STATUS.md](STATUS.md) for progress and [docs/MODS.md](docs/MODS.md) for optional mods such as Operation REVIVAL.

## Credits

By **wootbeer**: https://github.com/wootbeer

- **Original game:** BattleTech: A Game of Armored Combat (Sega Genesis, 1994), © FASA Corporation / Extreme Entertainment Group.
- **Framework:** [segagenesisrecomp](https://github.com/mstan/segagenesisrecomp), recomp-ui, and the 68000 and Z80 recompiler cores, by Matthew Stanley ([mstan](https://github.com/mstan)).
- **Libraries:**
  - ymfm (Aaron Giles)
  - Z80 emulator (Nicolas Allemand)
  - clowncommon (Clownacy)
  - xxHash (Yann Collet)
  - minicoro
  - rbengine contributors
  - SDL
  - Dear ImGui
- **Mods, codes and art:**
  - Operation REVIVAL by Vikfield (romhacking.net hack #4240), used only with your own copy of its patch.
  - The Game Genie and Action Replay codes published by the game's players.
  - Steam artwork from SteamGridDB and its contributors.

The same credits are in the launcher's **Credits** page and in the Esc menu under **System > About**, which opens the GitHub page.

## License

The game is © 1994 FASA Corporation / Extreme Entertainment Group. BattleTech is a trademark of its owners. The framework is licensed separately; see `segagenesisrecomp/LICENSE.md`.
