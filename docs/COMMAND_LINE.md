# Command line, portable mode, logs and Steam

## Command line

```
BattleTechRecomp [options] [rom]
```

| Option | What |
|---|---|
| `--rom <file>` | The ROM to play. Skips the launcher. |
| `--play` | Go straight into the game with the last ROM. |
| `--launcher` | Open the launcher even if it is set to be skipped. |
| `--fullscreen` / `--windowed` | Borderless fullscreen or a window. |
| `--<id>=<value>` | Change a setting. |
| `--<id> <value>` | The same. |
| `--set <id>=<value>` | The same. |
| `--list-settings` | Print every setting's id, current value and choices, then quit. |
| `--add-to-steam` | Add this copy of the game to Steam (see below), then quit. |
| `--help` | The option list. |

A setting changed on the command line is **saved**, just as if you changed it in the Esc menu.

Values:
- **On/off settings** take `on`/`off`, `yes`/`no`, `true`/`false` or `1`/`0`. A bare `--cheats.inf_ammo` means on. A ROM path after a bare switch stays the ROM.
- **Number settings** take a number in their range.
- **Choice settings** take the choice's name or the start of it. A number matches a choice named by it first (`3` is "Normal (3)", and for the starting mission `2` is "Rasalhague (2)"); otherwise it is the position, counting from 0. For example, `--cheats.start_lives 9`, `--cheats.start_mission=3` and `--video.screen_filter=crt` all work.

An unknown `--` option prints a warning and is skipped.

Examples:

```
BattleTechRecomp --play --video.screen_filter=crt --cheats.inf_ammo
BattleTechRecomp --rom battletech.md --display.fullscreen=borderless --audio.volume=70
BattleTechRecomp --controls.mouse_keys=on --input.p1.key.A=J --input.p1.pad.C=righttrigger+
```

### Settings

Run `--list-settings` to see each setting's current value. The ids:

| Id | Values |
|---|---|
| `display.fullscreen` | windowed, borderless, exclusive |
| `display.window_scale` | 1-10 |
| `graphics.linear_filter`, `graphics.integer_scale` | on/off |
| `video.screen_filter` | off, crt, scanlines, lcd |
| `video.bloom` | on/off |
| `audio.volume` | 0-100 |
| `audio.rate` | 8000-192000 |
| `audio.bypass_filter` | on/off |
| `system.rewind` | on/off |
| `launcher.skip` | on/off |
| `controls.right_stick_aim`, `controls.mouse_keys` | on/off ([CONTROLS.md](CONTROLS.md)) |
| `input.p1.device` | None, Keyboard, Gamepad, Keyboard and gamepad |
| `input.p1.pad_type` | 3-button, 6-button |
| `input.p1.deadzone` | 5-90 |
| `cheats.*` | see `--list-settings` and [CHEATS.md](CHEATS.md) |
| `mods.revival` | on/off: Operation REVIVAL, applied at the next reset ([MODS.md](MODS.md)) |

### Bindings

Player 1's keys and pad buttons are set per Genesis button. The buttons are Up, Down, Left, Right, A, B, C, Start, X, Y, Z and Mode.

- `--input.p1.key.<button>=<key>` takes an SDL key name: `J`, `Space`, `Left Shift`, `Keypad 5`, and so on.
- `--input.p1.pad.<button>=<pad>` takes an SDL controller button (`a`, `b`, `x`, `y`, `leftshoulder`, `dpup`, `start`, …) or an axis with a direction (`righttrigger+`, `leftx-`).
- `none` clears a binding.

## Portable mode

The game keeps its settings, cheats, battery saves and save states in one of two places:

- **The game's folder**, while `portable.txt` is there. This is the default: the first run writes `portable.txt`.
- **Your user profile**, if you delete `portable.txt`. That is `%LOCALAPPDATA%\btechrecomp\` on Windows, or `~/.config/btechrecomp/` (or `$XDG_CONFIG_HOME/btechrecomp/`) elsewhere. If that folder already exists, the first run uses it and doesn't write `portable.txt`.

To move between the two, copy the `.ini` files, `saves/` and `states/` across.

`GENESIS_USER_DIR` still overrides both. A Flatpak build of the game always uses the profile folder, and so does a macOS `.app`. An AppImage works like the tarball: `portable.txt` goes next to the `.AppImage` file. (A game merely started by Flatpak Steam is not a Flatpak build.)

## Logs

Logs go to the `logs` folder in the game's folder:

| File | What |
|---|---|
| `btech-console.log` | Everything the game printed this run. The previous run is `btech-console.log.previous`. |
| `last_error.log` | Written only if the game crashes or stops on an error. |
| `BTECH-feedback.replay` and the files next to it | A replay of the session, for reporting a bug. |

If the game's folder can't be written to (Program Files, an AppImage), `logs` goes in the settings folder instead. The first line of the console output names the log's path.

When reporting a problem, zip the whole `logs` folder.

## Steam Deck

- **Running it:** unpack `BattleTechRecomp-linux-x86_64.tar.gz` anywhere in your home folder and start `run.sh` (Add to Steam points Steam at it). The tarball needs only glibc 2.30 or newer, which SteamOS and any current desktop Linux have. It bundles SDL and the other libraries, and takes the graphics driver, Wayland, X11, ALSA and D-Bus libraries from the system, because those must match the machine.
- **Building that tarball:** `tools/build_deck.sh <rom> [output-dir]` builds and packages it inside Valve's Steam Runtime 3 "sniper" SDK container (Debian 11, glibc 2.31). It needs Docker. The first run also builds a Python 3.12 for the container, in about 2 minutes. `tools/package_linux.sh` is the packaging half. The framework's own `package_title.py` only packages its owner's repositories, so it isn't used here.
- **First run:** the game starts borderless fullscreen (Steam sets `SteamDeck=1`). Change this under Esc > Video, or with `--windowed`.
- **Adding it to Steam:** do this in **Desktop Mode** (Esc > System > Add to Steam, or `--add-to-steam`), then return to Game Mode. In Game Mode, Steam is the whole session and can't be closed, so the game refuses and says to switch to Desktop Mode. It also refuses when it was started from Steam.
- **Controls:** the Deck's controls reach the game as a standard gamepad. The right stick aims the torso, as on any pad ([CONTROLS.md](CONTROLS.md)).
- **Steam Flatpak:** its folder (`~/.var/app/com.valvesoftware.Steam`) is found too, but the Flatpak can only start the game if it is allowed to see the game's folder.

## Add to Steam

**System > Add to Steam** in the Esc menu, or `--add-to-steam`, adds the game to Steam as a non-Steam game. It works for every Steam account on the machine.

- If Steam is running, the menu option closes it, waits for it to exit, writes the shortcut and opens Steam again. `--add-to-steam` does the same.
- Running it again updates the entry; it doesn't add a second one, and keeps its Steam id, launch options and collections. The first change backs up `shortcuts.vdf` as `shortcuts.vdf.btech-backup`, and later runs keep that first backup.
- A tarball build is added through its `run.sh`, so its bundled libraries are used.
- If one Steam account's files can't be read or written, the others are still done and the message says which failed.
- If the game folder moves, run it again: Steam identifies the shortcut by the program's path.

Artwork is not shipped with the game. Steam's cover, wide capsule and banner are made from:

1. `steam_cover.png` / `.jpg` (portrait or square) and `steam_banner.png` / `.jpg` (wide), if you put them next to the program. You can download these from [SteamGridDB](https://www.steamgriddb.com/).
2. Otherwise, the SteamGridDB images whose addresses are built into `src/steam_shortcut.cpp` (`kArtUrls`), downloaded at that moment: a square cover and a wide Genesis-style banner.
3. Otherwise, Steam's plain placeholder.

The pictures are resized and cropped to Steam's sizes and saved in Steam's `config/grid/` folder.
