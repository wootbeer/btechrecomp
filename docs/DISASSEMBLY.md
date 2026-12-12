# BattleTech disassembly map

A first labeled map of the 68000 program in **BattleTech: A Game of Armored Combat (USA)**
(ROM CRC32 `409E5D14`, 2 MB). Code labels are in [`game/annotations.csv`](../game/annotations.csv)
(224 labels: 80 confirmed, 135 likely, 9 guesses). This page explains how the program fits together,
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
| `$FF14AE` | 250 x 16 | EnemyLog | Records of removed enemies (type, position) | likely | code |
| `$FF244E` | 32 x `$80` | EffectSlots | Projectiles: `+$34` type (Table C offset), `+$36` animation (0 = free), `+$3E`/`+$42` X/Y | confirmed | code, run |
| `$FF344E` | 40 | HudText | Text line of the HUD message ticker | likely | code |
| `$FF4074` | W | TileAnimPhase | 0-3, which quarter of the animated tiles steps this frame | likely | code |
| `$FF4090` | L | MissionRecord | Current mission record (`$5A` bytes; callbacks at `+$42/+$46/+$4A`, spawn list `+$2A`) | confirmed | code, run |
| `$FF40A0-$FF40A5` | 3 W | RandomState | `Random` (`$00F02A`) state | confirmed | code, run |
| `$FF4104` | L | MissionScriptPtr | Per-mission table chosen in `$009B5A` | likely | code |
| `$FF4106` | `$140` | EnemyTemplate | Scratch enemy built before copying to a slot | confirmed | code |
| `$FF4EC0-$FF4EC5` | 6 B | ObjectiveFlags | All six set = mission complete (`$00C3F2`) | confirmed | code |
| `$FF4ED9-$FF4EDC` | 4 B | BombPieces | Bomb pieces carried (status page "carrying N bomb pieces") | likely | code |
| `$FF4EE8` | B | CaptainRescued | Set by `$00B8DE` with the success message | guess | code |
| `$FF4F0A` / `$FF4F3A` | 8 B each / W | Checkpoints / count | Respawn checkpoints (X, Y, ...) | likely | code |
| `$FF4F50` | 2 B each, `$FF` end | SoundQueue | (kind, id) pairs; kind 1 = start, 0 = stop; flushed every other frame | confirmed | code |
| `$FF4F78` | buffer | DecompBuffer | Output of `DecompressELMR` | confirmed | code |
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
| `$FFF3EC` | B | DoubleStep | When set, object/effect/mech handlers run twice per frame | guess | code |
| `$FFF770` | B | MissionScriptFlag | Cleared at mission load, set by record callback `$008E12` | guess | code |
| `$FFF771` | B | LightningOn | Lightning flash effect | likely | code |
| `$FFF772` | B | MissionSuccess | Set with end code 0 | confirmed | code |
| `$FFF776` | B | DemoAbort | A button during the demo; restores `$FFCB38..` | likely | code |
| `$FFF77A` / `$FFF77C` / `$FFF778` | W / L / W | DemoMode / DemoPtr / DemoFrame | Attract-demo playback (negative mode) or recording | likely | code |
| `$FFF7D0` / `$FFF7D4` / `$FFF7D8` / `$FFF7DC` | L | MapPtrs | Map data from the mission record (`$FFF7D4` = per-block terrain attributes) | likely | code |
| `$FFF810` / `$FFF81A` | W | FireWeaponType / FireSlot | Scratch for `MechFireWeapon` | confirmed | code |
| `$FFF820` / `$FFF824` | W / 16 B each | CollisionCount / CollisionList | Per-frame bounding boxes (owner, x0, y0, x1, y1, z0, z1) | confirmed | code, run |
| `$FFFB44` | L | CollisionHit | Entry found by `CollisionQuery` | confirmed | code |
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

### Enemy struct (`$FFD9D0` + n x `$140`, 20 slots)

`+$34`/`+$38` X/Y, `+$58` behaviour index into Table D, `+$5A` facing, `+$5E` inactive/hidden,
`+$92`/`+$94` hit points / max, `+$9A` kind (`$63` = Star Captain), `+$A2` animation long (0 = free slot;
`$403A8` = aerofighter), `+$BA`/`+$BE` AI callbacks, `+$C2` init list. Filled by `EnemyInit` from the
init lists. (likely; code, run)

## Routine map

Names are those in `annotations.csv`; only the main entries are listed here.

- **Boot, main loop, interrupts:** `Reset` `$000200`, `ColdInit` `$00037A`, `GameMain` `$00F32C`,
  `GameFrameLoop` `$00F93C`, `VBlankHandler` `$01FE54`, `VBlankWork` `$016388`, `HBlankHandler` `$01FE62`.
- **Screens and mission flow:** `ShowLicenseScreen` `$019488`, `ShowSegaLogo` `$0029FA`,
  `ShowExtremeLogo` `$019506`, `ShowFASALogo` `$0195F4`, `IntroSequence` `$016A14`, `TitleScreen`
  `$01891C`, `OptionsScreen` `$01A434`, `PasswordScreen` `$01B1AC`, `MissionBriefing` `$0143E8`,
  `WeaponSelectScreen` `$0117C6`, `PauseScreen` `$011E9E`, `PauseStatusPage` `$012602`,
  `MissionCompleteScreen` `$0151C8`, `MissionFailedScreen` `$015B3E`, `GameOverDestroyed` `$01998A`,
  `GameOverTimeUp` `$019C66`, `GameOverBomb` `$01A178`, `EndingSequence` `$01900C`,
  `DualResultScreen` `$01AF34`, `MissionLoad` `$0042EC`, `MissionFrameUpdate` `$009380`,
  `Mission0Update`..`Mission4Update` (`$0093EC`, `$0093FA`, `$009470`, `$00940E`, `$00957A`),
  `CheckObjectivesComplete` `$00C3F2`, `MissionTimeoutCheck` `$00A634`, `BombCountdown` `$00947A`.
- **Input:** `ReadJoypad` `$0022AC` (also demo playback), `ReadControllers` `$00FE1E`,
  `ReadPad1Masked` `$01123E`, held-button masks `$01124E`/`$011280`/`$0112B2`/`$0112BA`,
  `WaitFramesOrButton` `$01119E`.
- **Player mech:** `MechUpdate` `$01C546`, `MechMovePlayer` `$00D4B8`, `MechHoldDirection` `$00DBE2`,
  `PadToLegDirection` `$00DC2A`, `MechAimTorsoFromPad` `$01D896`, `MechTurnTorso` `$01DF3E`,
  `MechTorsoVectors` `$01DF6E`, `MechBuildSprites` `$01C616`, `MechInit` `$010458`,
  `MechDamageTick` `$01D0DC`, `MechDeathSequence` `$01D264`, `MechRespawnAtCheckpoint` `$01D48C`.
- **Weapons and ammo:** `MechWeaponButtons` `$01E312`, `MechFireWeapon` `$01E4F2`, `DecrementAmmo`
  `$01E918`, `MechRecoil` `$01E8EA`, `MechGunMuzzlePos` `$01DFBE`; spawners `SpawnBullet` `$0036E8`,
  `SpawnArrowMissile` `$003918`, `SpawnInfernoFlame` `$003B72`, `SpawnGaussShot` `$003DAE`; mines go
  through `$009D2E`. Damage: `ProjectileHitTest` `$01E940`, `MechHitByShot` `$01EAEA`,
  `MechBumpDamage` `$01EBE2`, `MechCheckDestroyed` `$01EC8C`.
- **Enemies and objects:** `EnemyUpdateAll` `$01EFCA` (Table D), `EnemyThinkAll` `$01ECE0`,
  `EnemyMechThink` `$009376`, `EnemyMechAI` `$00CD0A`, `EnemySpawner` `$009908`, `SpawnEnemyFromList`
  `$009EBA`, `EnemyInit` `$00CE5A`, `EnemyApplyInitList` `$00CEA0`, `EnemyRemove` `$009F3A`,
  `SpawnAerotechs` `$00967E`, `RivalMechCheckpoint` `$009584`; objects `AllocObjectSlot` `$005F3A`,
  `UpdateObjects` `$006800` (Table B), `SpawnExplosion` `$006000`, `SpawnSmoke` `$006114`,
  `SpawnPickup` `$00631C`; collision `BuildCollisionList` `$01FCC4`, `CollisionQuery` `$01FC5C`,
  `MapPointBlocked` `$01FDBC`.
- **Effects / projectiles:** `AllocEffectSlot` `$0034CE`, `UpdateEffects` `$003584` (Table C),
  `BuildEffectSprites` `$0035EE`, handlers `EffBullet` `$0037A6`, `EffHomingMissile` `$0039BE`,
  `EffInferno` `$003C0A`, `EffGaussShot` `$003E30`, `EffEnemyShot` `$00403E`.
- **Camera and map:** `CameraUpdate` `$01BDDA`, `CameraComputeTarget` `$01BEE0`,
  `CameraSnapToTarget` `$01C0C8`, `CameraFollowTarget` `$01C178`, `ScrollMapPlane` `$00318A`,
  `InitMapGeometry` `$0048B4`, `AnimateMapTiles` `$00458E`, `RedrawMapCellAt` `$00C800`,
  `ReloadMapGraphics` `$01C2EE`.
- **HUD:** `LoadMissionHUD` `$0105F4`, `HUD_DrawDamageBar` `$0106EA`, `HUD_DrawAmmo` `$010936`,
  `HUD_DrawEnemyMechBar` `$010B76`, `HUD_DrawTimer` `$010E7A`, `EnemyMechProximity` `$01D01A`,
  `StartMessageTicker` `$005496`, `UpdateHUDMessage` `$005688`, sprites `BuildSpriteList` `$005302`.
- **Sound interface (Z80):** `Z80LoadDriver` `$001D84`, `SoundDriverInit` `$001E7A`, `SoundPlay`
  `$001EBA` (Z80 command `$10`+id), `SoundRelease` `$001EE0` (`$12`), `SoundStopAll` `$001F1C` (`$16`);
  the 68000 queue `SoundQueueStart` `$00E53C`, `SoundQueueStop` `$00E56C`, `SoundQueueFlush`
  `$00E5F8`, `SoundPlayPriority` `$00E650`. Commands go into a 64-byte ring at Z80 `$1B40`, write
  index at Z80 `$0036`; Z80 `$1B20`/`$1B21` is a DMA handshake (`Z80WaitIdle` `$001D0A`).
- **VDP, DMA, palette:** `VDP_DMAOrCopy` `$002012`, `VDP_FlushDMAQueue` `$00220E`, `VDP_DMAFill`
  `$002238`, `QueueVRAMDMA` `$005776`, `ResetVideoAndSound` `$002478`, `DecompressELMR` `$00929C`,
  `LoadTilesDMA` `$01605E`, `PrintString` `$013EA4`, fades `FadeOut` `$01622C`, `WaitFade` `$01637E`,
  `PaletteFadeStep` `$016292`.
- **Math:** `Random` `$00F02A`, `SeedRandom` `$00F05E`, `Atan2` `$01E066`, `SinLookup` `$00F0E6`,
  `RotateVector` `$00F078`, `Sqrt32` `$0047B2`.

## Dispatch tables

Also in `game/btech_tables.toml` (the recompiler seeds).

| Table | Where | Index | Entries |
|---|---|---|---|
| A | `$00A10A-$00A289`, dispatch `$009CBA` | self-relative words | 46 map-object script handlers (`$009CD2`..`$00A65E`) |
| B | `$006846`, dispatch `$006820` | object `+$1A` | 4 `ObjAnimateOnce` `$006D5A`, 8 `ObjPickupBounce` `$006882`, `$14` `ObjFallingDebris` `$006DFE`, `$18` `ObjMissionItem` `$0069BE`, `$1C` `ObjDropshipController` `$00650E`, `$20-$34` dropship parts `$006646-$0066F2`, `$38` `ObjLoopAnimation` `$006D8A` |
| C | `$0035CA`, dispatch `$0035A4` | effect `+$34` | 4 `EffBullet`, 8 `$0041D2`, `$C` `EffEnemyShot`, `$10` `EffInferno`, `$14` `EffHomingMissile`, `$18` `EffGaussShot`, `$1C` `$003EF8`, `$20` no-op (special-cased) |
| D | `$01F03A`, dispatch `$01F01C` | enemy `+$58` | 0 `$01F752`, 1 `$01F0CE`, 2 `$01F420`, 3 `$01F21C`, 4 `$01F056`, 5 `$01F5F0`, 6 `$01F36A` (enemy behaviours, not yet named) |
| Missions | `$0093D8`, call `$0093AE` | `$FFCB36` | `Mission0Update`..`Mission4Update` |
| Records | `$006F6A` / `$006F7E` | `$FFCB36` | mission records; callbacks `+$42` (start), `+$46` (per frame), `+$4A` (end) |
| Enemy callbacks | enemy `+$BA` / `+$BE` | from init lists | `$00338C`, `$0033A6`, `$0033D2`, `$0033FC`, `$00C91C`, `$00C970`, `$00C9BA`, `$00CA60`, `$00CACA` |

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

Open questions: the Table A map-object handlers and Table D enemy behaviours are not yet named; what
`$FFF3EC` (handlers run twice) is for; the leg animation routine `$00E2EA`; end code 4 (handled, never
set).
