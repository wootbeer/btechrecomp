# Mods

Mods are optional and off by default. The stock game stays the baseline.

## Operation REVIVAL (romhacking.net hack #4240)

[Operation REVIVAL](https://www.romhacking.net/hacks/4240/) by Vikfield is a balance and improvement hack. Its changes include:

- weapon names
- weapon stats
- some text and graphics
- the title text "OPERATION REVIVAL"

This project can run it on top of your normal ROM. Nothing from the hack is included; bring your own patch file.

1. Download **v1.2** of the hack. Put `BattleTech - Operation REVIVAL v1.2.ips` (or the same file renamed `revival.ips`) next to the game's executable, or in the settings folder.
2. Start the game with your normal, unpatched ROM (CRC32 `409E5D14`).
3. Turn on **Mods > Operation REVIVAL** in the Esc menu, or run with `--mods.revival=on`.
4. Use **System > Reset game** in the Esc menu, or restart the game. The change takes effect at the next reset, and turning it off works the same way.

The menu row shows the state: "v1.2", "(reset to apply)", "(reset to remove)", "patch file not found", or "unknown patch version" for any other file. The setting is saved in `mods.ini`.

How it works: the patch is checked by CRC32 (`FAF1D4EA`) and applied to the game in memory at reset. The ROM file on disk is never changed.

- The hack's data and graphics changes are copied in as they are.
- Its two code changes are the same Game Genie codes as the **Keep gun** and **No bump damage** cheats. The recompiled code already supports those, so they are switched on through the same hooks.

Checked: a scripted 12-checkpoint run from power-on into the first mission gives the same RAM and the same screenshots, byte for byte, as a build made straight from the patched ROM.

Save states remember whether the mod was on. Loading one puts the matching game data back, so a state saved with REVIVAL on also loads correctly with it off, as long as the `.ips` file is still there. Rewind does the same.

Cheats still work with the mod on. The max-ammo cheats override the hack's ammo values for the weapons they cover.
