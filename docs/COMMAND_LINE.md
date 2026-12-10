# Command line, portable mode and Steam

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
- **On/off settings** take `on`/`off`, `yes`/`no`, `true`/`false` or `1`/`0`. A bare `--cheats.inf_ammo` means on.
- **Number settings** take a number in their range.
- **Choice settings** take the choice's name, the start of its name, or its position counting from 0. For example, `--cheats.start_lives 9`, `--cheats.start_mission=3` (Mission 3) and `--video.screen_filter=crt` all work.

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
| `input.p1.deadzone` | 0-90 |
| `cheats.*` | see `--list-settings` and [CHEATS.md](CHEATS.md) |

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

`GENESIS_USER_DIR` still overrides both. AppImage and Flatpak builds always use the profile folder.

## Add to Steam

**System > Add to Steam** in the Esc menu, or `--add-to-steam`, adds the game to Steam as a non-Steam game. It works for every Steam account on the machine.

- If Steam is running, the menu option closes it, waits for it to exit, writes the shortcut and opens Steam again. `--add-to-steam` does the same.
- Running it again updates the entry; it doesn't add a second one. The first change backs up `shortcuts.vdf` as `shortcuts.vdf.btech-backup`.
- If the game folder moves, run it again: Steam identifies the shortcut by the program's path.

Artwork is not shipped with the game. Steam's cover, wide capsule and banner are made from:

1. `steam_cover.png` / `.jpg` (portrait or square) and `steam_banner.png` / `.jpg` (wide), if you put them next to the program. You can download these from [SteamGridDB](https://www.steamgriddb.com/).
2. Otherwise, the images at the addresses built into `src/steam_shortcut.cpp` (`kArtUrls`), downloaded at that moment.
3. Otherwise, Steam's plain placeholder.

The pictures are resized and cropped to Steam's sizes and saved in Steam's `config/grid/` folder.
