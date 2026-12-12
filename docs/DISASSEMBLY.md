# BattleTech disassembly map

A labeled map of the 68000 program in **BattleTech: A Game of Armored Combat (USA)**
(ROM CRC32 `409E5D14`, 2 MB). Code labels are in [`game/annotations.csv`](../game/annotations.csv)
(632 labels: 127 confirmed, 463 likely, 42 guesses; every recompiled function is named). This page explains how the program fits together,
lists the important RAM, and says how the map was made.

Confidence: **confirmed** = checked at run time or unambiguous in the code; **likely** = strong evidence
from the code; **guess** = plausible, not checked. "How found": *code* = read in the disassembly,
*run* = RAM dumps from scripted runs, *cheat* = published cheat codes already verified in this project.

## Layout of the ROM

| Range | Contents |
|---|---|
| `$000000-$0001FF` | Vectors and header |
| `$000200-$0004E3` | Reset, cold init, the main-loop stub (`$478`: `jsr GameMain; bra`) |
| `$000484-$001D09` | Z80 sound driver (data, copied to Z80 RAM) |
| `$001D0A-$01FE62` | 68000 code. The code is mostly hand-written assembly with some compiled C (functions that take stack arguments and use `pea`/`lea n(a7)`). |
| `$020000-` | Data: graphics, maps, tables (max ammo `$08F3E6`, weapon tables `$08F350-$08F40E`, enemy init lists `$089E00-$08B400`, mission records `$006F92-$0071AD` are the exception, in the code area) |

## Program flow

**Reset** (`$000200`) runs the standard Genesis init block, then `ColdInit` (`$00037A`) clears RAM and
VRAM, sets the VDP registers, enables interrupts (`move #$2300,sr`) and loops on `GameMain` (`$00F32C`),
which never returns.

**Interrupts.** V-blank (`$01FE54`) adds 1 to the frame counter `$FFFF0004` and calls `VBlankWork`
(`$016388`): CRAM upload from `$FFF2DC` when `$FFF3E3` is set, one palette-fade step, lightning flash.
H-blank (`$01FE62`) is a bare `rte`. All game logic runs in the foreground; frames are paced by
waiting for `$FFFF0004` to change.

**GameMain** (`$00F32C`) is one long routine:

1. Boot screens: license text (`$019488`, only on first power-on of version-0 hardware), SEGA logo
   (`$0029FA`), Extreme/Malibu (`$019506`), FASA (`$0195F4`), the intro (`$016A14`).
2. Title (`$01891C`): 1P START, DUAL START, OPTIONS. Options (`$01A434`) and the password screen
   (`$01B1AC`). The title also runs the attract demo (`$FFF77A` demo mode; `ReadJoypad` plays back the
   input list at `$FFF77C`).
3. Mission loop (`$00F574`): choose the mission record (`$006F6A[$FFCB36]`, or `$006F7E` in dual mode
   `$FFCA60`) into `$FF4090`, `MissionLoad` (`$0042EC`), briefing (`$0143E8`), armory (`$0117C6`), mech
   init (`$010458`), HUD and map load, dropship landing (`$0063BA`), record callback `+$42`.
4. **In-mission loop** (`GameFrameLoop`, `$00F93C`). Each pass is two frames:
   - both frames start with the colour cycle (`$011144`), scroll write (`$00FE54`) and DMA-queue flush
     (`$00220E`);
   - frame A: `$00AD5C`, animated tiles (`$00458E`), `MissionFrameUpdate` (`$009380`), collision list
     (`$01FCC4`), controllers (`$00FE1E`), then the player pass `$00FFE4`: `MechUpdate` on `$FFD264`,
     the two enemy slots at `$FFD750`, objects (`$006800`), effects (`$003584`), sprites;
   - frame B: `SoundQueueFlush` (`$00E5F8`), controllers, then the second pass `$00FEB2`: mech
     `$FFD4DA` and the 20 enemies at `$FFD9D0`;
   - then Start opens the pause panel (`$011E9E`), and the end-of-mission countdown runs.
5. End of mission: `$FFCA68` counts frames up to 30 after an end event; `$FFCA6A` holds the end code
   (table below). Record callback `+$4A` runs, then: success -> one extra life, debrief and password
   (`$0151C8`), next mission (or the ending `$01900C` when `$FFCB36` goes negative); failure -> a
   failure sequence, `$015B3E`, lives back to 3, title.

| `$FFCA6A` | Meaning | Set at |
|---|---|---|
| 0 | Mission complete | `$00C3F2` (all six objective flags), `$00B8DE` |
| 1 | Player mech destroyed (on the last life it ends the game; otherwise respawn) | `$01D36A` |
| 2 | Star Captain (enemy type `$63`) destroyed | `$00D9E4`, `$01EA2E` |
| 3 | Mission timer ran out | `$00A654` |
| 4 | Mission index 0: the central assembly plant was destroyed before the material gathering sites (`$FF4ED1` clear); `$FFCA68` starts at 15, sound `$75`, no fade, then the `GameOverBomb` sequence | `$00B804` (`AssemblyPlantDestroyed`, Table E) |
| 5 | Bomb timer ran out | `$00954C` |

Mission index `$FFCB36` (0-4) is not the play order. Checked by playing each one (briefing text and
debrief screens):

| Play order | `$FFCB36` | Planet / setting | Goal | Password | Special rule |
|---|---|---|---|---|---|
| 1 | 1 | Alshain, grassland | Four installations of the Draconis Combine | (new game) | - |
| 2 | 0 | Rasalhague, desert | Rasalhague operation | `STJNNN` | Countdown timer (end code 3) |
| 3 | 3 | Ridderkerk, arctic | FedCom's Nais research centre and base | `GRBCHV` | Ice: sliding on tiles listed at `$9458` |
| 4 | 2 | Avon, jungle | Drop ship plant behind a stone wall | `BBYLND` | Fuel-air bomb countdown (end code 5) |
| 5 | 4 | Swamp (planet not named) | Recover the giftake DNA canisters | `BMBRMN` | Slow walk on tiles listed at `$966E` |

After mission 5 the index goes negative and the ending runs.

## RAM map

Addresses are 68000 addresses (`$FFxxxx`). The player mech struct and the enemy struct have their own
tables below.

| Address | Size | Name | Meaning | Conf. | How found |
|---|---|---|---|---|---|
| `$FF0004` | L | FrameCounter | +1 every V-blank; cleared at mission start | confirmed | code, run |
| `$FF0024` / `$FF0028` | L | ScrollX / ScrollY | Values `WriteScrollRegs` writes to the VDP scroll | likely | code |
| `$FF0044` | `$280` | SpriteTable | Sprite attribute list built each frame; `$FF3478` = bytes used | likely | code |
| `$FF0544` / `$FF0548` | L | MapBlockDefs / MapLayout | Block definitions (after the `TMGC` tag) and the map layout (1 byte per 32x32 block) | confirmed | code |
| `$FF054C` / `$FF054E` | W | MapWidth / MapHeight | Map size in 32-px blocks (mission 1: 100 x 64) | confirmed | code, run |
| `$FF0550` / `$FF0552` | W | MapPixelW / MapPixelH | Map size in pixels (camera clamp) | confirmed | code, run |
| `$FF0554` / `$FF0556` | W | MapMaxX / MapMaxY | Pixel size minus 20 (walk limits) | confirmed | code |
| `$FF0562-$FF056A` | W | HudMsg* | HUD text message timer and position | likely | code |
| `$FF056C` / `$FF0570` / `$FF0578` | W | Dropship X / Y / state | Dropship landing at mission start | likely | code |
| `$FF0CB6` | 30 x `$44` | ObjectSlots | Objects: `+$1A` type (Table B offset), `+$1C` animation pointer (0 = free), `+$2E`/`+$30` X/Y | confirmed | code, run |
| `$FF05F6` / `$FF0696` / `$FF0786` | lists | MapItems / Rubble / Fires | Hidden map items that appear as pickups when the player comes near; hot rubble that hurts mechs and enemies standing in it (`RubbleDamageTick`; damage, x, y, radius squared); burning fires that make smoke (`$FF0786`, 16 x 8, 150 frames, `UpdateFires`) | likely | code |
| `$FF0806` | 150 x 8 | PointRecords | Mission index 1: points of the terrain cells `$9E-$A1` that block mechs (`Mission1CellHit`); mission index 0: the first 8 are the material-site smoke timers (`UpdateSiteSmoke`) | likely | code |
| `$FF14AE` | 250 x 16 | DormantEnemies | Enemies parked off screen (init list offset, HP, position, facing, wake radius); `WakeDormantEnemies` brings them back (88 records in mission 1) | confirmed | code, run |
| `$FF244E` | 32 x `$80` | EffectSlots | Projectiles: `+$34` type (Table C offset), `+$36` animation (0 = free), `+$3E`/`+$42` X/Y | confirmed | code, run |
| `$FF344E` | 40 | HudText | Text line of the HUD message ticker | likely | code |
| `$FF4074` | W | TileAnimPhase | 0-3, which quarter of the animated tiles steps this frame | likely | code |
| `$FF4090` | L | MissionRecord | Current mission record (`$5A` bytes; callbacks at `+$42/+$46/+$4A`, spawn list `+$2A`) | confirmed | code, run |
| `$FF40A0-$FF40A5` | 3 W | RandomState | `Random` (`$00F02A`) state | confirmed | code, run |
| `$FF409A` / `$FF443A` | W / 12 B each | SpawnPoints | Count / list of enemy spawn points from the map list (x, y, init list or object code, facing, radius) | likely | code |
| `$FF409C` / `$FF48EA` | W / 8 B each | Mortars | Mission index 0 mortar positions (`Mission0Mortars`) | likely | code |
| `$FF409E` / `$FF49EA` | W / 12 B each | MapTargets | Destructible map targets: cell, x, y, hit points, drop, event code (`$10-$1F` selects a Table E handler) | confirmed | code, run |
| `$FF40D6` / `$FF4246` | W / 10 B each | PyramidGuns | Mission index 1 guns powered by the four pyramids | likely | code |
| `$FF40BC` / `$FF40BE` | W | RivalTarget | Where the computer mech steers (the player) | likely | code |
| `$FF40DA-$FF40DE` | 3 W | RivalRespawn | Position used to re-place the rival mech (map code `$B4`) | guess | code |
| `$FF40E6-$FF40F5` | 4 L | SpawnTables | Four pointers per mission from `$89FB4` + 16 x `$FFCB36`: T0 (map units), T1 (mines, pop-up gun, flyover, Star Captain), and the bay-door tables used by object codes `$21-$30` | confirmed | code, run |
| `$FF40F6` `$FF40F8` `$FF40FA` `$FF40FE` `$FF4100` `$FF4102` `$FF4EBC` `$FF4EBE` | W | TargetCounters | Parts left of each objective; counted up by the map list, down by the Table E handlers | likely | code |
| `$FF4104` | L | MissionScriptPtr | Per-mission table chosen in `$009B5A` (shot speed factor in `EnemyAimSetup`) | likely | code |
| `$FF4106` | `$140` | EnemyTemplate | Scratch enemy built before copying to a slot | confirmed | code |
| `$FF4DAA` | 256 B | TargetIndexByCell | Map cell type -> map target number + 1 | likely | code |
| `$FF4EAA` | B | AIMechMoving | Set while `MechMoveAI` runs (computer-driven mech) | likely | code |
| `$FF4EAC-$FF4EB3` / `$FF4ECC-$FF4ECF` | 4 W / 4 B | Pyramids | Mission index 1: target number of each power pyramid / pyramid destroyed | likely | code |
| `$FF4EC0-$FF4EC5` | 6 B | ObjectiveFlags | All six set = mission complete (`$00C3F2`); `$FF4EC3` = Star Captain rescued (`StarCaptainRescueCheck`) | confirmed | code |
| `$FF4ED0-$FF4EE2` | B each | MissionFlags | Per-mission objective flags (launch sites `$4ED0`, gathering sites `$4ED1`, ..., radar jammers `$4EE1`, genetic material `$4EE2`) | likely | code |
| `$FF4ED9-$FF4EDC` | 4 B | BombPieces | Bomb pieces carried (status page "carrying N bomb pieces") | likely | code |
| `$FF4EE8` | B | CaptainRescued | Set by `$00B8DE` with the success message | guess | code |
| `$FF4EFE` / `$FF4F06` | 4 W / W | MapFlash | Map rectangle redrawn highlighted and its restore timer (`MapFlashRestore`) | guess | code |
| `$FF4F0A` / `$FF4F3A` | 8 B each / W | Checkpoints / count | Respawn checkpoints (X, Y, ...) | likely | code |
| `$FF4F50` | 2 B each, `$FF` end | SoundQueue | (kind, id) pairs; kind 1 = start, 0 = stop; flushed every other frame | confirmed | code |
| `$FF4F78` | buffer | DecompBuffer | Output of `DecompressELMR` | confirmed | code |
| `$FF5C5C` / `$FF755C` / `$FF8E5C` / `$FFA75C` | `$1900` B each | MapLayers | Per-cell map layers (door/visibility, overlay, target cells, target cell ids); patched when buildings fall (`ApplyMapPatch`) | likely | code |
| `$FFC25C` / `$FFCB60` | buffer / L | DMAQueue / end pointer | VDP register words queued for the next flush; `$FFCB5E` = queue mode on | confirmed | code |
| `$FFCA5C` | W | MapTileSet | Tile set / zoom graphics index (2 at mission start) | likely | code |
| `$FFCA5E` | W | ZoomShift | 0 normal, 1 = zoomed out x2 (dual mode, mechs far apart) | likely | code |
| `$FFCA60` | W | DualMode | Two-player (DUAL START) game | confirmed | code |
| `$FFCA64` / `$FFCA66` | W | PlayerFrozen / AimFrozen | Set during the dropship landing | likely | code |
| `$FFCA68` | W | MissionEndTimer | 0 while playing; counts to 30 after an end event | confirmed | code |
| `$FFCA6A` | W | MissionEndCode | See the table above | confirmed | code |
| `$FFCA78` / `$FFCA7A` | W | DualWinsP1 / P2 | Dual-mode round wins | likely | code |
| `$FFCA7C` | W | KillCount | Enemies destroyed (status page) | likely | code |
| `$FFCA7E` | W | MechKills | Times the second mech was destroyed | likely | code |
| `$FFCA82` / `$FFCA84` | W | Pad1 / Pad2 | Buttons this frame: Start `$80`, A `$40`, C `$20`, B `$10`, R 8, L 4, D 2, U 1 | confirmed | code, run |
| `$FFCA86` / `$FFCA88` | W | CameraX / CameraY | World position of the screen's top-left | confirmed | run, earlier work |
| `$FFCA8A` / `$FFCA8C` | W | CameraTargetX / Y | Target the camera moves toward | likely | code, run |
| `$FFCAC2` | B | InfiniteLivesFlag | Nonzero: no life lost (also skips ammo use, see `$01E918`) | likely | code |
| `$FFCAC3` | B | UnlimitedAmmoFlag | Game's own unlimited-ammo flag (Action Replay `FFCAC3:01`) | confirmed | cheat, code |
| `$FFCAC4` | W | InvulnerableFlag | Nonzero: damage `$FFD424` and `$FFD43E` cleared every loop | likely | code |
| `$FFCAC6` | W | Lives | 3 at start, -1 on death, +1 per completed mission | confirmed | cheat, code, run |
| `$FFCACA` / `$FFCAD4` | 5 W each | ControlConfigP1 / P2 | Control options copied into the mech at init (`+$150..`) | likely | code |
| `$FFCAF2` / `$FFCAF4` | W | HeldMaskP1 / P2 | Buttons ignored until released | confirmed | code |
| `$FFCAF6` | W | EnemyMechNear | 1P: the enemy mech is close (its HUD bar shows) | likely | code |
| `$FFCAFC` | W | MissionTimer | Countdown; negative = no timer (mission 1 reads `$FFFF`) | confirmed | cheat, code, run |
| `$FFCB30` / `$FFCB32` / `$FFCB34` | W | MusicTimer / SoundLockout / WarnCooldown | Sound timers; while `$FFCB32` runs no queued sounds play | confirmed | code |
| `$FFCB36` | W | MissionIndex | Current mission 0-4 (negative after the last one) | confirmed | cheat, code, run |
| `$FFCB38-$FFCB42` | 6 W | SavedSettings | Mission, weapons, flags saved by the title around the attract demo | likely | code |
| `$FFD0AC` / `$FFCEE4` | lists | SpriteRecs2 / SpriteRecs1 | Sprite record pointers for the two passes | likely | code |
| `$FFD264` | `$276` | PlayerMech | Player 1 mech (table below) | confirmed | code, run |
| `$FFD4DA` | `$276` | SecondMech | Player 2 in dual mode, otherwise the enemy (rival) mech | confirmed | code, run |
| `$FFD750` | 2 x `$140` | Mech2Enemies | Enemy-format slots processed in the player pass | likely | code |
| `$FFD9D0` | 20 x `$140` | Enemies | Enemy slots (table below) | confirmed | code, run |
| `$FFF2DC` | 64 W | PaletteCurrent | Uploaded to CRAM in V-blank | confirmed | code |
| `$FFF35C` | 64 W | PaletteTarget | Fade target (lines at `$F35C/$F37C/$F39C/$F3BC`) | confirmed | code |
| `$FFF3DE` / `$FFF3E2` / `$FFF3E3` | W / B / B | FadeSpeed / FadeActive / CRAMDirty | Palette fade control | confirmed | code |
| `$FFF3EC` | W (read as B) | DoubleStep | Unused catch-up switch: the effect, object, mech and enemy-animation loops run a second step when its high byte is set, but the only writes clear it (twice per loop pass); 0 in every dump | confirmed | code, run |
| `$FFF770` | B | RadarJammed | Set at mission start for mission indexes 3 and 4 (`RecordStartRadarJam`), cleared when the radar sites / jammers fall; the pause radar page checks it | likely | code |
| `$FFF771` | B | LightningOn | Lightning flash effect | likely | code |
| `$FFF772` | B | MissionSuccess | Set with end code 0 | confirmed | code |
| `$FFF776` | B | DemoAbort | A button during the demo; restores `$FFCB38..` | likely | code |
| `$FFF77A` / `$FFF77C` / `$FFF778` | W / L / W | DemoMode / DemoPtr / DemoFrame | Attract-demo playback (negative mode) or recording | likely | code |
| `$FFF7D0` / `$FFF7D4` / `$FFF7D8` / `$FFF7DC` | L | MapPtrs | Map data from the mission record (`$FFF7D4` = per-block terrain attributes) | likely | code |
| `$FFF810` / `$FFF81A` | W | FireWeaponType / FireSlot | Scratch for `MechFireWeapon` | confirmed | code |
| `$FFF820` / `$FFF824` | W / 16 B each | CollisionCount / CollisionList | Per-frame bounding boxes (owner, x0, y0, x1, y1, z0, z1) | confirmed | code, run |
| `$FFFB44` | L | CollisionHit | Entry found by `CollisionQuery` | confirmed | code |
| `$FFFB48` | buffer | MessageBuffer | INCOMING MESSAGE ... text built by `StartIncomingMessage` | likely | code |
| `$FFFFFE` | W | WarmBootMarker | `$8442` after the first boot (skips the license screen) | confirmed | code |

### Mech struct (`$FFD264` player, `$FFD4DA` second mech; `$276` bytes)

| Offset | Size | Meaning | Conf. | How found |
|---|---|---|---|---|
| `+$000-$0FF` | | Sprite piece records (legs, torso, guns) | likely | code |
| `+$104` / `+$108` | W | World X / Y (feet) | confirmed | earlier work, run |
| `+$10C` | W | Height above ground (drop/jump) | likely | code |
| `+$110` | W | Torso 16-way direction index | confirmed | code, run |
| `+$112` | W | Leg 8-way direction (0 up, 2 right, 4 down, clockwise) | confirmed | run |
| `+$12C` / `+$12E` | W | Aim offset used by the camera | likely | code |
| `+$132` / `+$136` | L | Push/velocity (recoil, knockback) | likely | code |
| `+$148` | W | Hit-flash frames | likely | code |
| `+$170` | W | Invulnerable/blink frames (`$5A` after a respawn) | confirmed | code |
| `+$172` | W | Slow terrain (walks every 3rd frame) | likely | code |
| `+$174` | W | Torso turn rate | confirmed | earlier work, code |
| `+$184` / `+$186` / `+$188` | W | Height and half width/depth of the collision box | confirmed | code, run |
| `+$1BC` | W | Charge counter for charge weapons | confirmed | code, run |
| `+$1C0` | W | Armour damage (permanent) | confirmed | cheat, code, run |
| `+$1CA` | W | Armour rating; destroyed when (`+$1C0` + `+$1DA`)/4 >= it (player 150) | confirmed | code, run |
| `+$1DA` | W | Temporary damage (shown with damage; recovers 2 per tick) | confirmed | code, run |
| `+$1E8` | W | Selected slot: 0 = A, 1 = B, 2 = C | confirmed | run |
| `+$1EA/+$1EC/+$1EE` | W | Weapon type in slots A/B/C (0 MG, 1 AC, 2 Inferno, 3 Large laser, 4 Thunder mines, 5 PPC, 6 LRM, 7 Arrow, 8 Gauss); new game 8, 0, 6 | confirmed | run, code |
| `+$1F6/+$1F8/+$1FA` | W | Ammo for slots A/B/C (`$FFD45A/C/E`); `$FFFF` written to `+$1F6` when the gun is shot off | confirmed | cheat, run |
| `+$1FC/+$1FE/+$200` | W | Frames since each slot last fired (refire delay) | confirmed | run |
| `+$208` / `+$20A` | W | Torso angle / target (0 up, clockwise) | confirmed | earlier work, run |
| `+$210` | W | Sliding (ice) | likely | code |
| `+$222` | W | Stored walk direction while B held | confirmed | earlier work, code |
| `+$224` | W | Buttons last frame | confirmed | run |
| `+$232` | W | Death sequence timer (0 = alive, ends at `$40`) | confirmed | code |
| `+$234` | W | Dead / inactive | confirmed | code |
| `+$272` | L | Current checkpoint (second mech) | likely | code |

### Enemy struct (`$FFD9D0` + n x `$140`, 20 slots; also the 2 slots at `$FFD750`)

Filled by `EnemyInit` from the init lists ((offset, value) pairs; offsets from `$A2` store longs).

| Offset | Size | Meaning | Conf. | How found |
|---|---|---|---|---|
| `+$34` / `+$38` | W | World X / Y | confirmed | code, run |
| `+$3C` / `+$3E` | W | Height above ground / vertical speed (jumping mines, rising gun) | likely | code |
| `+$40` / `+$44` | L | Drift velocity (Table D 5) | likely | code |
| `+$4C` / `+$4E` | W | Half width / depth of the collision box | likely | code |
| `+$54` / `+$56` | W | Hit-flash frames / saved palette word | likely | code |
| `+$58` | W | Behaviour, index into Table D | confirmed | code, run |
| `+$5A` | W | Facing (16-way, or 8-way when `+$5C` = 3); negative in a list = random | confirmed | code, run |
| `+$5E` | W | Hidden / emerging frames (no map collision) | likely | code |
| `+$60` / `+$62` | W | Item dropped when destroyed / drop on every n-th kill | likely | code |
| `+$64` / `+$66` | W | Animation frame / frame count; behaviour state for Table D 1-6 | likely | code |
| `+$68` / `+$6A` | W | Frame timer / period | likely | code |
| `+$6C` / `+$6E` / `+$74` | W | Timer / period of callback `+$BA`; faster period in mission index 1 after the radar site | likely | code |
| `+$76` / `+$78` / `+$7A` | W | Same for callback `+$BE` | likely | code |
| `+$7C` / `+$7E` | W | Weapon index (range `$8F36E`, speed `$8F35A`, sound `$8F3AA`) / gun height | likely | code |
| `+$88` | W | Mode flag (fleeing for `EnemyKeepDistance`, seen-on-screen for the flyover) | likely | code |
| `+$8E` | W | Wake radius squared for dormant mines (`$1FA4` = 90 px) | likely | code |
| `+$90` | W | Contact damage to a mech | likely | code |
| `+$92` / `+$94` | W | Hit points / maximum | confirmed | code, run |
| `+$96` | W | Explosion size | likely | code |
| `+$98` | W | Never made dormant (spawned at once, kept off screen) | likely | code |
| `+$9A` | W | Kind: 0-3 ground units, 4 mines, 5 aircraft, `$63` Star Captain, `$64` Thunder mine, -1 flyover | likely | code, run |
| `+$9E` | L | Collision-list entry | likely | code |
| `+$A2` / `+$A6` | L | Animation table normal / zoomed out (`+$A2` = 0: free slot) | confirmed | code, run |
| `+$AA` / `+$AE` | L | Per-frame X / Y step tables (walking units) | likely | code |
| `+$B2` | L | Muzzle offsets by facing | likely | code |
| `+$BA` / `+$BE` | L | AI callbacks | confirmed | code |
| `+$C2` | L | Init list (also stored in the dormant list) | confirmed | code |
| `+$C6` | L | Frame of the last turn (turns at most every 20 frames) | likely | code |
| `+$11A-$13E` | | Shot set-up scratch (`EnemyAimSetup`) | likely | code |

### Enemy types (spawn tables)

`$FF40E6` (T0) and `$FF40EA` (T1) point at lists of init lists. T1 is the same in every mission; T0 differs a little
per mission (`m` = mission index). Identified from the init lists, the code and screenshots of runs (anim at the
enemy's on-screen position).

| Entry | Anim | Kind, HP | Behaviour / callbacks | What it is |
|---|---|---|---|---|
| T0+0 | `$3FF48` | 3, 4 | draw; `EnemyKeepDistance` | foot soldiers (likely) |
| T0+4 | `$40038` | 0, 40 | draw; `EnemyKeepDistance` | small walking battle-armour figure (seen) |
| T0+8 | `$40348` | 1, 60 | draw, 16-way; turn to player | small flat vehicle (seen) |
| T0+$C | `$40418` | 2, 100 | draw; turn to player | tank (seen) |
| T0+$10 | `$40228` | 3, 8 | Table D 5; `EnemyCircleNearPlayer` | fast vehicle |
| T0+$14 | `$402C8` | 0, 100 | draw, 16-way, fixed | dome gun turret (seen) |
| T0+$18 / +$1C / +$20 | `$403A8` / `$40488` | 5, 30-40 | draw | aircraft (`$403A8` is also the mission 1 aerofighter); m0 +$20 is a wall gun (`EnemyWallGunFire`) |
| T1+0 | `$3FDF0` | 3, 200 | Table D 1; `EnemyAimAndFire` | gun that rises out of the ground and hovers (missions 4, 5) |
| T1+4 | `$3FE80` | 4, 1 | Table D 2 | proximity mine (wakes within 90 px) |
| T1+8 | `$403A8` | 2, 30 | draw | aerofighter (wing of five, unused by the map lists) |
| T1+$C | `$3FE80` | 4, 1 | Table D 3; `EnemyCbFacePlayer` | jumping mine |
| T1+$10 | `$3FEC0` | 4, 40 | Table D 4 | booby trap left by a mission item |
| T1+$14 | `$3FE80` | `$64`, 1000 | Table D 6 | the player's Thunder mine |
| T1+$18 | `$40328` | -1, 20000 | `EnemyFlyoverStrafe` | strafing flyover (mission index 1) |
| T1+$1C | `$3FEC8` | `$63`, 400 | `StarCaptainRescueCheck` | the Star Captain |

## Routine map

Names are those in `annotations.csv`; only the main entries are listed here.

- **Boot, main loop, interrupts:** `Reset` `$000200`, `ColdInit` `$00037A`, `GameMain` `$00F32C`,
  `GameFrameLoop` `$00F93C`, `VBlankHandler` `$01FE54`, `VBlankWork` `$016388`, `HBlankHandler` `$01FE62`.
- **Screens and mission flow:** `ShowLicenseScreen` `$019488`, `ShowSegaLogo` `$0029FA`,
  `ShowExtremeLogo` `$019506`, `ShowFASALogo` `$0195F4`, `IntroSequence` `$016A14`, `TitleScreen`
  `$01891C`, `OptionsScreen` `$01A434`, `PasswordScreen` `$01B1AC`, `MissionBriefing` `$0143E8`,
  `WeaponSelectScreen` `$0117C6` (helpers `ArmorySetWeapon`, `ArmoryCursorBlink`, `ArmoryMechSprite`,
  `ArmoryWeaponHighlight`, `LoadWeaponPanelScreen`), `PauseScreen` `$011E9E`, `PauseDrawPage` `$012602` (radar page:
  `RadarCollectBlips` `$0140C2`, `RadarPageFrame` `$014066` and the `RadarBlip*`/`RadarDraw*` helpers),
  `MissionCompleteScreen` `$0151C8`, `MissionFailedScreen` `$015B3E`, `GameOverDestroyed` `$01998A`,
  `GameOverTimeUp` `$019C66`, `GameOverBomb` `$01A178`, `EndingSequence` `$01900C`,
  `DualResultScreen` `$01AF34`, intro scenes `IntroScene1`..`IntroScene5` (`$016D74`-`$018012`), briefing text
  (`LoadBriefingScreen` `$0145B0`, `BriefingTypeText` `$01455C`, `BriefingPutChar`, `BriefingControlCode`,
  `BriefingAnimateFace`), ending scroll (`EndingScrollADec`/`AInc`/`B`), `PasswordCursorSprites` `$01B7CC`, `MissionLoad` `$0042EC`, `MissionFrameUpdate` `$009380`,
  `Mission0Update`..`Mission4Update` (`$0093EC`, `$0093FA`, `$009470`, `$00940E`, `$00957A`),
  `UpdateSiteSmoke` `$005BE2` (mission index 0), `SpawnStarCaptain` `$009D40`, `PyramidsCheckAll` `$00B64E`,
  `RidderkerkCheckComplete` `$00C4B2`, `AssemblyPlantBlast` `$00AC0E`,
  `CheckObjectivesComplete` `$00C3F2`, `MissionTimeoutCheck` `$00A634`, `BombCountdown` `$00947A`.
- **Input:** `ReadJoypad` `$0022AC` (also demo playback), `ReadControllers` `$00FE1E`,
  `ReadPad1Masked` `$01123E`, held-button masks `$01124E`/`$011280`/`$0112B2`/`$0112BA`,
  `WaitFramesOrButton` `$01119E`.
- **Player mech:** `MechUpdate` `$01C546`, `MechMovePlayer` `$00D4B8`, `MechHoldDirection` `$00DBE2`,
  `PadToLegDirection` `$00DC2A`, `MechAimTorsoFromPad` `$01D896`, `MechTurnTorso` `$01DF3E`,
  `MechTorsoVectors` `$01DF6E`, `MechBuildSprites` `$01C616`, `MechInit` `$010458`,
  `MechDamageTick` `$01D0DC`, `MechDeathSequence` `$01D264`, `MechRespawnAtCheckpoint` `$01D48C`; sprites
  `MechPoseDispatch` `$01C954` (table `$1C964` by `+$142`), `MechBuildBodySprites` `$01CB4C`, `MechSpriteOrder`
  `$01C874`; airborne drift `MechApplyDrift`/`MechAirSteerPad`/`MechAirSteerAI`; `MechJumpJets` `$01D4E4` (only its
  landing path is reachable).
- **Weapons and ammo:** `MechWeaponButtons` `$01E312`, `MechFireWeapon` `$01E4F2`, `DecrementAmmo`
  `$01E918`, `MechRecoil` `$01E8EA`, `MechGunMuzzlePos` `$01DFBE`, aim help `MechAutoAim` `$01D95A`; spawners `SpawnBullet` `$0036E8`,
  `SpawnArrowMissile` `$003918`, `SpawnInfernoFlame` `$003B72`, `SpawnGaussShot` `$003DAE`; mines go
  through `$009D2E`. Damage: `ProjectileHitTest` `$01E940`, `MechHitByShot` `$01EAEA`,
  `MechBumpDamage` `$01EBE2`, `MechCheckDestroyed` `$01EC8C`.
- **Enemies and objects:** `EnemyUpdateAll` `$01EFCA` (Table D), `EnemyThinkAll` `$01ECE0`,
  `EnemyMechThink` `$009376`, `EnemyMechAI` `$00CD0A`, `EnemySpawner` `$009908`, `SpawnEnemyFromList`
  `$009EBA`, `EnemyInit` `$00CE5A`, `EnemyApplyInitList` `$00CEA0`, `EnemyMakeDormant` `$009F3A`,
  `SpawnAerotechs` `$00967E`, `RivalMechCheckpoint` `$009584`; objects `AllocObjectSlot` `$005F3A`,
  `UpdateObjects` `$006800` (Table B), `SpawnExplosion` `$006000`, `SpawnSmoke` `$006114`,
  `SpawnPickup` `$00631C`, pickup handlers (table `$6982`: `PickupRepair`, `AmmoPickup*`, `RefillAmmoFromList`;
  the ammo ones also refill on a respawn), fires and rubble (`StartFire`, `UpdateFires`, `RubbleDamageTick`); collision `BuildCollisionList` `$01FCC4`, `CollisionQuery` `$01FC5C`,
  `MapPointBlocked` `$01FDBC`, `MapBoxBlocked` `$01FAEA`, `MapBoxHighCells` `$01FA96`.
- **Effects / projectiles:** `AllocEffectSlot` `$0034CE`, `UpdateEffects` `$003584` (Table C),
  `BuildEffectSprites` `$0035EE`, handlers `EffBullet` `$0037A6`, `EffHomingMissile` `$0039BE`,
  `EffInferno` `$003C0A`, `EffGaussShot` `$003E30`, `EffEnemyShot` `$00403E`.
- **Camera and map:** `CameraUpdate` `$01BDDA`, `CameraComputeTarget` `$01BEE0`,
  `CameraSnapToTarget` `$01C0C8`, `CameraFollowTarget` `$01C178` (`CameraStepX`/`CameraStepY`), `ScrollMapPlane` `$00318A`,
  `InitMapGeometry` `$0048B4`, `DrawMapTileStrip` `$002B58`, `BuildMapLayers` `$00EAEC` (unpacks the map
  layers and numbers the target buildings), `AnimateMapTiles` `$00458E`, `RedrawMapCellAt` `$00C800`,
  `ReloadMapGraphics` `$01C2EE`.
- **HUD:** `LoadMissionHUD` `$0105F4`, `HUD_DrawDamageBar` `$0106EA`, `HUD_DrawAmmo` `$010936`,
  `HUD_DrawEnemyMechBar` `$010B76`, `HUD_DrawTimer` `$010E7A`, `EnemyMechProximity` `$01D01A`,
  `StartMessageTicker` `$005496`, `UpdateHUDMessage` `$005688`, sprites `BuildSpriteList` `$005302`.
- **Sound interface (Z80):** `Z80LoadDriver` `$001D84`, `SoundDriverInit` `$001E7A`, `SoundPlay`
  `$001EBA` (Z80 command `$10`+id), `SoundRelease` `$001EE0` (`$12`), `SoundStopAll` `$001F1C` (`$16`); `Z80CmdBegin` pops its return address, so the code after each call
  to it is a separate entry (`SoundPlay_Body`, `Z80SendByteArg_Body`, ...);
  the 68000 queue `SoundQueueStart` `$00E53C`, `SoundQueueStop` `$00E56C`, `SoundQueueFlush`
  `$00E5F8`, `SoundPlayPriority` `$00E650`. Commands go into a 64-byte ring at Z80 `$1B40`, write
  index at Z80 `$0036`; Z80 `$1B20`/`$1B21` is a DMA handshake (`Z80WaitIdle` `$001D0A`).
- **VDP, DMA, palette:** `VDP_DMAOrCopy` `$002012`, `VDP_FlushDMAQueue` `$00220E`, `VDP_DMAFill`
  `$002238`, `QueueVRAMDMA` `$005776`, `ResetVideoAndSound` `$002478`, `DecompressELMR` `$00929C`,
  `LoadTilesDMA` `$01605E`, `PrintString` `$013EA4`, fades `FadeOut` `$01622C`, `WaitFade` `$01637E`,
  `PaletteFadeStep` `$016292`.
- **Frame passes and sprites:** `PlayerPass` `$00FFE4` (frame A), `SecondMechPass` `$00FEB2` (frame B),
  `SpriteRecordsToScreen` `$01C05C`, `ExpandSpriteRecords` `$010128`, `ShiftOtherPassSprites` `$0102B2`,
  `MergeSpriteLists` `$0102F0`, `QuickSortSprites` `$0050D0`; menu screens use `SpriteListBegin`/`Add`/`End`
  (`$01BB66`, `$01BBE4`, `$01BCD0`) and the text helpers `PrintAt8000`/`PrintAtE000`, `PutChar8000`/`PutCharE000`.
- **Enemy life cycle:** spawn points (`AddSpawnPoint` `$009E3A`, `EnemySpawner`), dormant list
  (`EnemyMakeDormant` `$009F3A`, `ParkOffscreenEnemies` `$010390`, `WakeDormantEnemies` `$005D9E`), turning
  (`EnemyTurnToward` `$00CB2A`, `EnemyTurnAway` `$00CBC6`), firing (`EnemyFireAtPlayer` `$01F818`,
  `EnemyAimSetup`, `EnemySpawnShot` `$01F932`), damage (`EnemyTakeDamage` `$00D99A`, `EnemyDestroyed`
  `$00D9D0`, `EnemyDropItem` `$00DA30`), contact (`EnemyContactHit` `$00CF7E`, `MechRamEnemy` `$00D02C`).
- **Explosions and the map:** `AreaDamage` `$00D11C` (radius, damage, hurts the player only when d4 != 0),
  `MapCellTakeDamage` `$00A938` (then Table E), `RegisterMapTarget` `$00A660`, `RemoveDestroyedTarget`
  `$00C4E4`, `MapTerrainDamageAt` `$00AA3C` (exploding tiles, the Avon stone wall `WallSectionHit`),
  `ApplyMapPatch` `$00AC88`, `MapLineOfSight` `$00EA1A`, map scans for `MapBoxBlocked` (`$004A28`-`$004C82`).
- **Objectives and messages:** `ShowObjectiveDone` `$00C294`, `NextObjectiveText` `$00C29C`,
  `StartIncomingMessage` `$00BA32`, mission items (`ItemDispersalDevice`..`ItemGeneticMaterial`),
  `SummonThunderbolt` `$00B986`, mission specials `Mission0Mortars` `$00A562`, `Mission1Flyovers` `$009754`,
  `UpdatePyramidGuns` `$00A30E`, `PowerPyramidSparks` `$00B692`.
- **Computer mech:** `MechMoveAIBody` `$00D698`, `RivalMechSteer` `$00E05E` and helpers, `MechAnimateLegs`
  `$00E2EA` (walk cycle for every mech), `MechFootstepSound` `$00E67C`.
- **Math:** `Random` `$00F02A`, `SeedRandom` `$00F05E`, `Atan2` `$01E066`, `SinLookup` `$00F0E6`,
  `RotateVector` `$00F078`, `Sqrt32` `$0047B2`.

## Dispatch tables

Also in `game/btech_tables.toml` (the recompiler seeds).

| Table | Where | Index | Entries |
|---|---|---|---|
| A | `$00A10A-$00A289`, dispatch `$009CBA` | map object code (> `$10`) | 46 map-object handlers run once at mission load (`LoadMapObjectList`); table below |
| B | `$006846`, dispatch `$006820` | object `+$1A` | 4 `ObjAnimateOnce` `$006D5A`, 8 `ObjPickupBounce` `$006882`, `$14` `ObjFallingDebris` `$006DFE`, `$18` `ObjMissionItem` `$0069BE`, `$1C` `ObjDropshipController` `$00650E`, `$20-$34` dropship parts `$006646-$0066F2`, `$38` `ObjLoopAnimation` `$006D8A` |
| C | `$0035CA`, dispatch `$0035A4` | effect `+$34` | 4 `EffBullet`, 8 `EffArtilleryShell`, `$C` `EffEnemyShot`, `$10` `EffInferno`, `$14` `EffHomingMissile`, `$18` `EffGaussShot`, `$1C` `EffShellBurst` (a landed `$18` shell), `$20` `EffSpark` (run from `BuildEffectSprites`, not the table) |
| D | `$01F03A`, dispatch `$01F01C` | enemy `+$58` | 0 `EnemyBhvDraw`, 1 `EnemyBhvRiseAndHover`, 2 `EnemyBhvProximityMine`, 3 `EnemyBhvJumpingMine`, 4 `EnemyBhvBoobyTrap`, 5 `EnemyBhvFastVehicle`, 6 `EnemyBhvThunderMine` |
| E | `$00AA28` (5 pointers by `$FFCB36`), dispatch `$00A9FE` in `MapCellTakeDamage` | target event `$10-$1F` | per-mission objective handlers when a map target is destroyed: `PyramidDestroyed0-3` (`$18-$1B`), `AssemblyPlantDestroyed` (`$10`/`$1C`), `TargetEv11Destroyed`..`TargetEv16Destroyed` (shared by several missions), `DropShipPlantDestroyed`, `RidderkerkRadarDestroyed`, `ResearchCentreDestroyed`, `MainBaseDestroyed`, `RadarJammerDestroyed`, and no-ops. Seeded in `btech_tables.toml` since round 15. |
| Mission items | `$006982`, dispatch `$006976` | item `+$3C` | `ItemDispersalDevice`, `ItemNitrousCanister`, `ItemDetonator`, `ItemNone`, `ItemGeneticMaterial` |
| Status colours | `$012D62`, dispatch `$012D5A` | `$FFCB36` | `StatusObjColoursM0`, `M1`, `M2`, `M3`, `M4` |
| Missions | `$0093D8`, call `$0093AE` | `$FFCB36` | `Mission0Update`..`Mission4Update` |
| Records | `$006F6A` / `$006F7E` | `$FFCB36` | mission records; callbacks `+$42` (start), `+$46` (per frame), `+$4A` (end) |
| Enemy callbacks | enemy `+$BA` / `+$BE` | from init lists | `EnemyAimAndFire` `$00338C`, `EnemyWallGunFire` `$0033A6`, `EnemyCbFacePlayer` `$0033D2`, `EnemyCircleNearPlayer` `$0033FC`, `EnemyNoCallback` `$003420`, `EnemyFireWhenInRange` `$00C91C`, `EnemyTurnToPlayerCb` `$00C970`, `EnemyFlyoverStrafe` `$00C9BA`, `EnemyKeepDistance` `$00CA60`, `StarCaptainRescueCheck` `$00CACA` |

Table A by object code (the map list of each mission record `+$18`: 5-byte entries code, param, param, x/32, y/32).

| Codes | Handler | What it places |
|---|---|---|
| `$11` / `$12` / `$13` | `MapObjTurret` / `MapObjHoverVehicle` / `MapObjSpawnT0_20` | an enemy at once (or dormant until on screen) |
| `$21-$30`, `$61-$64` | `AddCodedSpawnPoint`, `MapObjSpawnPointM4` | bay-door spawn point (enemy from `$FF40EE`/`$FF40F2`) |
| `$31` / `$32` / `$34` | `MapObjRiseGun` / `MapObjProximityMine` / `MapObjJumpingMine` | T1 enemies |
| `$33` `$35-$39` | `MapObjTankSpawnPoint`, `MapObjSpawnPoint1C`, `MapObjAircraftSpawnPoint`, `MapObjInfantrySpawnPoint`, `MapObjFastVehicleSpawnPoint`, `MapObjElementalSpawnPoint` | spawn point (`AddSpawnPoint`); `EnemySpawner` releases units within 600 px |
| `$45` / `$46` | `MapObjAerofighterWing` | five aerofighters (unused) |
| `$53-$56` | `MapObjPyramidGun0-3` | mission index 1 guns fed by the pyramids |
| `$A1-$A8`, `$AE-$B0`, `$BB` | `MapObjTargetEv10`..`Ev1F` | objective target with event `$10-$1F` (`RegisterMapTarget`) |
| `$A9-$AC` | `MapObjPyramid0-3` | the four power pyramids (events `$18-$1B`) |
| `$AD` | `MapObjMortarPit` | mission index 0 mortar |
| `$B1` | `MapObjBuilding` | plain destructible target |
| `$B2` / `$B3` / `$B4` / `$B5` / `$B6` | `MapObjPlayerStart` / `MapObjCheckpoint` / `MapObjRivalRespawn` / `MapObjMarkerB5` / `MapObjPickup` | positions and pickups |
| `$14-$20`, `$3A-$52`, rest | `$009B26` (rts), `MapObjNopB7-B9` | nothing |

Table E handlers seen in the ROM (mission index 0): event `$10` assembly plant (end code 4 when too early, success when all parts are down), `$11` launch sites (stops the timer), `$12` material gathering sites; index 1: `$11` radar site, `$12` mech bays, `$13` aerotech hangars, `$14` DCMS compound, `$18-$1B` pyramids; index 2: `$14` drop ship plant (success); index 3: `$14` main base, `$15` research centre, `$16` radar sites; index 4: `$16` radar jammers.

## How to extend

Tools:

- `python3 tools/m68dis.py <rom> <hexaddr> <count>`: Capstone 68000 disassembler (`pip install capstone`).
- The recompiler's decoded-instruction list `generated/btech/btech_code.txt` (in the build folder) has
  every instruction address it reached; `btech_decls.h` lists the 608 function entries
  (`func_XXXXXX`). Disassembling exactly those addresses gives a clean listing with function breaks.
  A cross-reference of absolute RAM addresses per function is a quick way to find who owns a variable.
- The headless game: `SDL_AUDIODRIVER=dummy xvfb-run -a ./BattleTechRecomp --rom <rom> --no-launcher
  --input-script <file>` with `WAIT`, `PRESS`, `HOLD`/`RELEASE`, `DUMP_RAM`, `SCREENSHOT`, `WRITE_RAM*`,
  `ASSERT_RAM*`. From power-on, START presses at 1500 frames and then every 120-200 frames reach the
  first mission at about frame 3500.

- `python3 tools/coverage_sweep.py <game folder> <rom>`: plays every mission, ending and failure path
  and checks that all of it ran as native code; its input scripts are a starting point for new runs.

Method:

1. Read a routine in the listing, note the RAM and struct offsets it touches, and name it from what it
   does (sounds played, strings and tables it points at, who calls it).
2. Confirm RAM meanings with dumps: dump before and after one action (fire A, walk right, pause) and
   diff. Example from this pass: firing A, B and C set `+$1E8` to 0, 1, 2, reset the matching refire
   timer and took one round from `+$1F6/+$1F8/+$1FA`.
3. Add a line to `annotations.csv` only at an instruction start (check against `btech_code.txt`),
   with a confidence tag, and update the tables here.

How the labels are used:

- `game/game.toml` names the file (`annotations = "annotations.csv"`; the recompiler runs from `game/`).
  Each function label becomes a `/* Name */` comment above its function in the generated C, so
  `generated/btech/btech_partNN.c` is readable. Labels inside a function (such as `GameFrameLoop`)
  are kept in the file but get no comment.
- For named crash reports, copy `game/annotations.csv` next to your ROM as
  `annotations_from_disasm.csv`; the game loads it from there at start-up.

Answered in the second pass: Table A, C, D and the enemy callbacks are named (tables above); `$FFF3EC` is a
catch-up switch that nothing sets; `$00E2EA` is the walk cycle; end code 4 is the mission index 0 failure for
destroying the assembly plant too early (set by a Table E handler).

Recompilation gap found and fixed: the Table E handlers (`$00AA28`) were not decoded. Destroying radar dish
48 in mission index 1 (target HP set to 1 by `WRITE_RAM16 FF4C30 1`, counter `$FF40F6` = 1) ran `$00B842`
in the interpreter floor (19033 interpreted instructions), although the game went on correctly (RADAR SITE
DESTROYED, `$FF4EC0` set). The 19 handlers and `$009D40` are now seeds in `btech_tables.toml`; the same run is
fully native and sets the same flag. A check of every other indirect `jsr`/`jmp` site in the code found no
further undecoded targets (`$00D684`, which calls through `+$26E`, is never called).

Third pass: the 150 unnamed functions are named (53 of all labels are guesses). About 30 are fragments:
continuations after `Z80CmdBegin`, shared tails and exits, alternate entries (`QueueDMARegsSaved`,
`SpawnSmokeD5`, `MechGunMuzzlePosDir`), table entries (dropship parts `$24-$34`, `EffTableNop`, `PickupNop`,
`MapObjNop`, `MechPoseNone`) and the exception stubs `LineEmuTrapLoop` / `TrapRte`. `$009D40` is
`SpawnStarCaptain`: the last event-`$16` target brings out the Star Captain where it fell. Renamed:
`ScatterMapDebris` -> `ExplodeSteppedCell` (it explodes the special cell a mech steps on), `PauseStatusPage` ->
`PauseDrawPage` (it draws every pause page, the radar included). `WaitStartPress` is called by `PauseScreen`
(the first passes missed pc-relative calls). Two oddities in the original code, not the recompiler:
`PaletteFlashFade` writes each colour one word too far, and `MechJumpJets` clears its trigger before testing it.
The first is a real bug with an optional fix (Esc > Fixes, `src/fixes.c`); the second is a cut feature (no mech
is ever given jet fuel).

Easy guesses checked afterwards: by run, `PaletteFlashFade` (A/B palette dumps), `RecordFrameM0` (writing
`$FF057D` starts the countdown) and `PlayObjectiveJingle` (`$FF4EE8` set when the radar site falls); by code,
`ObjNegateScaleY`, `Mission1TileTrigger`, `ResetMapScrollZoom`, `DetectPad2`, `ClearPlanesAndScroll`,
`TraceFirstTarget` (note corrected: it starts from the first empty cell) and `MechTurnAllowed`, renamed
`MechDirectionHeld` (it reports a held d-pad direction, not every 16th frame).

Open questions: the exact sprites of the aircraft entries (`$403A8`, `$40488`) and of `$3FDF0`; what sets
`$FF057D` (mission index 0 record callback); which mechs use poses `$A` and `$C` (`MechPoseASprites`,
`MechPoseCSprites`); the building-numbering details in `BuildMapLayers` (its helpers are guesses).
