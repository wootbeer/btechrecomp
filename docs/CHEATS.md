# Cheats

Open the Esc menu and go to **Cheats**. Settings are saved in `cheats.ini` next
to the game.

## Built-in codes

| Menu row | Code | How it is done here |
|---|---|---|
| Infinite ammo | Game Genie AXYT-CA3Y | hooks around the ammo decrement at $1E936 |
| Infinite lives | Game Genie AX7T-AA7L | hooks around `subq.w #1,$FFCAC6` at $FBAA |
| No permanent damage from shots | Game Genie AMZT-CA4Y | hooks around $1EB54 |
| No permanent damage from objects | Game Genie AM0A-CA26 | hooks around $1EC1C |
| Don't lose gun from overheating | Game Genie ATGA-CA54 | hooks around $10C7A |
| Danger overheating | Game Genie PLKT-EXXA | ROM data patch, $029360 = C96A |
| Mines are everywhere | Game Genie AVGA-AAG0 | hook at $4CD6 |
| Starting lives 1/2/4/5/7/9 | Game Genie AH3T/AM3T/AX3T/A13T/A93T/BH3T-AAHL | hook at $F3F0 |
| Starting mission 2/3/4/5 | Game Genie AD3T/AS3T/AM3T/AX3T-AAHW | hook at $F3F8 |
| Machine gun holds 999 | Game Genie 693T-TGHG | ROM data patch |
| Auto cannon / Inferno / Large laser / Thunder mines / LRM hold 500 | Game Genie 8X3T-TCHJ / TCHL / TCHN / TCHR / TCHW | ROM data patches |
| PPC / Arrow / Gauss hold 250 | Game Genie 9M3T-TAHT / TAHY / TAH0 | ROM data patches |
| Infinite time | Action Replay FFCAFC:09FF | RAM write every frame |
| Infinite energy | Action Replay FFD43E:0000, FFD424:0000 | RAM writes every frame |
| Take less damage | Action Replay FFD424:0000 | RAM write every frame |
| Infinite A / B / C button weapon | Action Replay FFD45A:0063, FFD45C:03E7, FFD45E:03E7 | RAM writes every frame |
| Unlimited ammunition (game's flag) | Action Replay FFCAC3:01 | RAM write every frame |

Starting lives and starting mission take effect when a new game starts.

The starting-mission codes set the mission to 0, 3, 2 and 4 (the game writes 1).
The labels are the published ones. Tested here, they load the desert,
arctic, jungle and swamp missions.

### Why some codes needed rework

A Game Genie changes ROM bytes. In this port, the 68000 code was translated
to C when the game was built, so changing the code bytes no longer does
anything. Codes that change data (ammo limits, Danger overheating) still
patch the ROM image. Codes that change code are rebuilt in `src/cheats.c` as
hooks (listed in `game/game.toml`) that have the same effect as the patched
instruction.

## Your own codes: cheats.txt

Turn on **Codes from cheats.txt** and put one code per line in `cheats.txt`.
It is read from the settings folder (beside `cheats.ini`), or, if there is
none there, from next to the game. `#` starts a comment.

```
FFCAFC:09FF     # Action Replay: 4 hex digits write a word, 2 write a byte
9M3T-TAH0       # Game Genie on ROM data
AXYT-CA3Y       # Game Genie on code: only the ones in the table above
```

- Action Replay codes must be RAM addresses: `FFxxxx:xx` writes a byte,
  `FFxxxx:xxxx` a word (at an even address). They are written every frame.
- Game Genie codes on data (address $020000 and up) patch the ROM image.
- Game Genie codes on code (below $020000) only work if they are in the table
  above; they work as that menu row while "Codes from cheats.txt" is on (the
  row itself isn't changed or saved). Others are reported in the log and ignored.

`C3BT-AA5A` ("Mission Select infinite lives") is one of those. It patches $004360,
which is not a lives routine in this ROM. It is probably for another revision.
Use Infinite lives instead.

## Fixes for original-game bugs

**Esc > Fixes** has optional fixes for bugs in the 1994 game. They are off by default, so the game plays exactly like the cartridge unless you switch one on. They are saved in `fixes.ini` and also work from the command line (for example `--fixes.palette_flash=on`). Like cheats, a fix that is on turns off online play.

| Fix | What the original game does | With the fix |
|---|---|---|
| Fix the red flash palette | When the Rasalhague assembly plant is destroyed too early, the red flash writes each colour into the next slot and runs on into the palette it should fade back to. The screen breaks into speckled colours and jumps to white. | A clean red flash that fades back to the normal colours, then the game goes on as before. |

Not a bug: the game has unused code for jump jets (hovering with fuel and flame sprites). The routine is switched off on purpose (it never reads the button) and no mech is ever given fuel, so it is a cut feature rather than something to fix.

## In-game passwords (Genesis)

These are part of the game and work as they do on a Genesis:

| Effect | How |
|---|---|
| Play as the enemy mech | On the Tiburon screen press Down, A, X, then enter XTRM3K as a password |
| Infinite ammo | BRN521 |
| Mission 2 / 3 / 4 / 5 (Rasalhague / Ridderkerk / Avon / swamp) | STJNNN / GRBCHV / BBYLND / BMBRMN |

The other published passwords (M1R0G3, MKWFLL, 65C816, B1GBND, FSPRNG, YHWX11,
RCSDN3, R1CHRD, BLLTCH, MCHLCS) are for the SNES version.
