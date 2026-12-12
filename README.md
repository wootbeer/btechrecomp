# btechrecomp

A static recompilation of **BattleTech: A Game of Armored Combat** (Sega Genesis, Extreme Entertainment Group, 1994) to native C, built on the [segagenesisrecomp](https://github.com/mstan/segagenesisrecomp) framework.

This is an unofficial fan project. No game data is included; you need your own copy of the cartridge.

**Beta (0.1.x):** the whole game plays through, but there may still be bugs. Please report them on the [issues page](https://github.com/wootbeer/btechrecomp/issues).

## Features

- **Screen filters**: CRT, Scanlines, LCD, and Bloom (Esc menu → Video)
- **Rebind controls in game**: keys, pad buttons, device, pad type and deadzone (Esc menu → Input)
- **Modern controls**: dual-stick (left stick walks the legs, right stick aims the torso) or WASD + mouse aim (Esc menu → Controls; see [docs/CONTROLS.md](docs/CONTROLS.md))
- **Cheats**: the published Game Genie and Action Replay codes, plus your own in `cheats.txt` (Esc menu → Cheats; see [docs/CHEATS.md](docs/CHEATS.md))
- **Bug fixes**: optional fixes for bugs in the original game, off by default (Esc menu → Fixes; see [docs/CHEATS.md](docs/CHEATS.md#fixes-for-original-game-bugs))
- **Operation REVIVAL**: play hack #4240 from its `.ips` file on your normal ROM (Esc menu → Mods; see [docs/MODS.md](docs/MODS.md))

## Playing

1. Download the release for your system: `BattleTechRecomp-windows-x64.zip` for Windows, or `BattleTechRecomp-linux-x86_64.tar.gz` for Linux and Steam Deck.
2. Unpack it into a folder you can write to (Desktop, Documents, your home folder). Settings, saves and logs are kept in that folder.
3. Start `BattleTechRecomp.exe` (Linux and Steam Deck: `run.sh`). In the launcher, choose **Change ROM**, pick your BattleTech ROM (see [Supported ROM](#supported-rom)), then start the game.
4. Press **Esc** in game (or **Back + Start** on a pad) for the menu: video, sound, controls, cheats, mods, save states and Add to Steam.

Controls and the menu are described in [docs/CONTROLS.md](docs/CONTROLS.md), and command-line options in [docs/COMMAND_LINE.md](docs/COMMAND_LINE.md).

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

### Making a release

- **Windows:** `.\tools\make_release.ps1 -Rom C:\dev\battletech.md` builds the release profile into `..\build\btech-release` and writes `..\build\BattleTechRecomp-windows-x64.zip` (with a `.sha256`). It bundles every DLL the program needs and their licences (from MSYS2's package files) and refuses to pack ROMs, saves, settings or logs.
- **Linux / Steam Deck:** `tools/build_deck.sh <rom>` (see above).
- **Android:** see [Building for Android](#building-for-android).
- **Check before publishing:** `python tools/coverage_sweep.py <bin folder> <rom>` plays every mission and ending and checks that all of it runs as native code.

### Building for Android

**Windows with Android Studio:** in Android Studio open *Tools > SDK Manager*. On the *SDK Platforms* tab tick Android 15 (API 35). On the *SDK Tools* tab tick *Show Package Details*, then Build-Tools 35.0.0, NDK (Side by side) 27.1.12297006 and Android SDK Platform-Tools, and press Apply. Then, with MSYS2 set up as for `build.ps1`:

```powershell
.\build_android.ps1 -Rom C:\dev\battletech.md
```

It uses Android Studio's SDK (`%LOCALAPPDATA%\Android\Sdk`) and Java (`C:\Program Files\Android\Android Studio\jbr`), builds to `..\build\btech-android` and prints the APK's path. Add `-Install` to install it on a phone connected by USB with USB debugging on.

**Other systems:** you need Java 17+, CMake 3.24+, Ninja, a C compiler and the same SDK packages (see [segagenesisrecomp/docs/ANDROID.md](https://github.com/mstan/segagenesisrecomp/blob/main/docs/ANDROID.md)):

```bash
python3 tools/android_build.py --rom <rom> --build-dir ../build/btech-android --android-sdk "$ANDROID_HOME"
```

The app's settings are in [android/game.gradle](android/game.gradle); its icon and the box art (`boxart.png`) are drawn by `tools/make_icon.py`. The Android screens come from the framework, with BattleTech's changes in `lib-patches/segagenesisrecomp/0004-android-launcher-and-touch-controls.patch`, `0005-touch-menu-swipe.patch` and `lib-patches/recomp-ui/0001-touch-menu-scroll.patch`.

**On the phone:** the start screen has **Play** (straight into the game if you chose to skip the launcher) and **Open launcher** (always shows the launcher). In the game, press Back, or tap the screen and use **Menu**, for the options menu; swipe the menu up and down to reach every section (the arrows show there is more). Touch controls appear when you touch the screen and hide when you use a controller; besides the d-pad, A/B/C and Start they have **Turbo** (hold to fast-forward) and **Rewind**. With a controller, the right stick aims the torso as on PC (Controls > Right stick aims the torso). The APK has no ROM in it: on first start the player picks their own BattleTech cartridge image (the same USA cartridge as on PC). There is no Add to Steam row and online play is off on Android.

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

This project's code is licensed under the [PolyForm Noncommercial License 1.0.0](LICENSE.md), the same license as the segagenesisrecomp framework: free to use, share and change for any noncommercial purpose. Anyone you share it with must also get the license and its `Required Notice` line. The framework and libraries keep their own licenses (in the release packages, under `licenses/`).

The game is © 1994 FASA Corporation / Extreme Entertainment Group. BattleTech is a trademark of its owners. No game data is included.
