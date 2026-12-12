# BattleTech Recomp

A native PC, Steam Deck and Android version of **BattleTech: A Game of Armored Combat** (Sega Genesis, 1994), made by recompiling the game's code to C with the [segagenesisrecomp](https://github.com/mstan/segagenesisrecomp) framework.

This is a fan project. No game data is included: you need your own copy of the cartridge.

**Beta:** the whole game plays through, but there may still be bugs. Please report them on the [issues page](https://github.com/wootbeer/btechrecomp/issues). See [CHANGELOG.md](CHANGELOG.md) for what's in each release.

## Features

- Windows, Linux, Steam Deck and Android
- Save states and rewind
- Screen filters: CRT, scanlines, LCD and bloom
- Rebind keys and controller buttons in game
- Dual-stick play (right stick aims the torso) or mouse and WASD ([docs/CONTROLS.md](docs/CONTROLS.md))
- Cheats, including the Game Genie and Action Replay codes ([docs/CHEATS.md](docs/CHEATS.md))
- Optional fixes for bugs in the original game
- Operation REVIVAL hack as a mod ([docs/MODS.md](docs/MODS.md))
- Portable mode, command-line options and Add to Steam ([docs/COMMAND_LINE.md](docs/COMMAND_LINE.md))

## Playing

**Windows:** unzip `BattleTechRecomp-windows-x64.zip` somewhere you can write to (Desktop, Documents) and run `BattleTechRecomp.exe`.

**Linux and Steam Deck:** unpack `BattleTechRecomp-linux-x86_64.tar.gz` and run `run.sh`. On a Steam Deck, do this in Desktop Mode, then use **System > Add to Steam** in the game's menu so it shows up in Game Mode.

**Android:** install `BattleTechRecomp-android-arm64.apk`, open it, tap **Import game ROM** and pick your ROM, then **Play**.

On PC the launcher asks for your ROM the first time. Then press **Play**. In the game, press **Esc** (or **Back + Start** on a controller, or **Back** on Android) for the menu.

## Supported ROM

| | |
|---|---|
| Game | BattleTech: A Game of Armored Combat (USA), `GM T-22066 -00` |
| Size | 2,097,152 bytes (`.bin` or `.md`, not `.smd`) |
| CRC32 | `409E5D14` |
| SHA-1 | `ee22ae12053928b652f9b9f513499181b01c8429` |

## Building

You need Git, Python 3.11+ and CMake 3.24+. Clone with submodules:

```bash
git clone --recurse-submodules https://github.com/wootbeer/btechrecomp.git
```

**Windows:** install MSYS2 with its MinGW64 GCC, CMake, Ninja and SDL2 packages (`build.ps1` lists them if any are missing), then:

```powershell
.\build.ps1 -Rom C:\path\to\battletech.md
```

The game is built to `build\btech\bin\BattleTechRecomp.exe`. Run the same command again after changes; it only rebuilds what changed.

**Linux:** install GCC, Ninja and the SDL2 and OpenGL development packages, then:

```bash
python3 segagenesisrecomp/tools/build_title.py --title . --rom /path/to/battletech.bin --build-dir build/btech
```

**Steam Deck / Linux release:** `tools/build_deck.sh <rom>` builds inside Valve's Steam Runtime with Docker and writes `build/deck/BattleTechRecomp-linux-x86_64.tar.gz`. It runs on any Linux with glibc 2.30 or newer, SteamOS included.

**Windows release:** `.\tools\make_release.ps1 -Rom C:\path\to\battletech.md` writes `build\BattleTechRecomp-windows-x64.zip` with every DLL it needs and their licences.

**Android:** in Android Studio's SDK Manager install Android 15 (API 35), Build-Tools 35.0.0, NDK 27.1.12297006 and Platform-Tools (tick *Show Package Details* on the SDK Tools tab to see the exact versions). With MSYS2 set up as above:

```powershell
.\build_android.ps1 -Rom C:\path\to\battletech.md -Install
```

It writes `build\android\BattleTechRecomp-android-arm64.apk`. `-Install` puts it on a phone connected by USB.

To release an APK it has to be signed with your own key. Make the key once, keep it outside the project folder and back it up: without it you can't publish updates that install over the old version.

```powershell
mkdir $HOME\android-keys
& "C:\Program Files\Android\Android Studio\jbr\bin\keytool.exe" -genkeypair -v -keystore $HOME\android-keys\btech.jks -alias btech -keyalg RSA -keysize 4096 -validity 10000
```

Then make `$HOME\android-keys\btech.properties` with:

```
storeFile=btech.jks
storePassword=<your password>
keyAlias=btech
keyPassword=<your password>
```

and build with `-SigningFile $HOME\android-keys\btech.properties`. That builds the release version. On other systems use `python3 tools/android_build.py --rom <rom> --build-dir <dir> --android-sdk "$ANDROID_HOME"` with Java 17 to 23.

**Before a release:** `python3 tools/coverage_sweep.py <bin folder> <rom>` plays every mission and ending and checks that all of it runs as recompiled code.

The ROM is only read during the build. Nothing from it is copied into the repo.

## Project layout

| Path | What |
|---|---|
| `game/` | Recompiler settings, jump tables, function names and game hooks |
| `src/` | Menus, controls, cheats, fixes, filters, Steam and command line |
| `lib-patches/` | Small changes to the two submodules, applied at build time |
| `android/` | Android app settings and icon |
| `tools/` | Build, release and test scripts |
| `docs/` | Controls, cheats, mods, command line and a map of the game's code ([DISASSEMBLY.md](docs/DISASSEMBLY.md)) |
| `segagenesisrecomp/`, `recomp-ui/` | The framework and its launcher (submodules) |

## Credits

By **wootbeer** (https://github.com/wootbeer).

- **Original game:** BattleTech: A Game of Armored Combat, © 1994 FASA Corporation / Extreme Entertainment Group.
- **Framework:** [segagenesisrecomp](https://github.com/mstan/segagenesisrecomp), recomp-ui and the 68000 and Z80 recompiler cores, by Matthew Stanley ([mstan](https://github.com/mstan)).
- **Libraries:** SDL, Dear ImGui, ymfm (Aaron Giles), Z80 emulator (Nicolas Allemand), clowncommon (Clownacy), xxHash (Yann Collet), minicoro, rbengine.
- **Operation REVIVAL** by Vikfield (romhacking.net hack #4240). Used only with your own copy of its patch.
- The Game Genie and Action Replay codes published by the game's players.
- Steam artwork from SteamGridDB and its contributors.

## License

The code in this repo is under the [PolyForm Noncommercial License 1.0.0](LICENSE.md), the same as the framework. You can use, share and change it for anything noncommercial. If you share it, include the license and its `Required Notice` line. The framework and libraries keep their own licenses (in `licenses/` in each release).

BattleTech is a trademark of its owners. This project is not affiliated with them.
