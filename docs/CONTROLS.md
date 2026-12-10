# Controls

The original controls still work: the d-pad (or left stick) walks the mech.
The torso turns toward the walking direction first, then the legs follow.
Holding B keeps the legs walking the same way while the d-pad aims the torso.

Two modern options are in the F1 menu under **Controls** (saved to `controls.ini`):

| Option | Default | What it does |
|---|---|---|
| Right stick aims the torso | On | Dual-stick play. Left stick walks the legs, right stick points the torso (and the guns). Let go and, after half a second, the torso turns back to the legs. |
| Mouse and WASD | Off | WASD walks the legs, the mouse cursor aims the torso. Left / right / middle click are A / B / C. The cursor becomes a crosshair. |

The keyboard and pad bindings from the launcher still apply as well.

Notes:

- The torso turns at the game's own speed, so aiming still feels like a
  BattleMech, and weapons fire in the game's 16 directions.
- While you aim, the legs always follow the left stick / WASD, even while B
  is held.
- Mouse aim starts when the mouse moves over the game window, and stops when
  the right stick is used or the cursor leaves the window.
- The camera leads toward where the torso points, as in the original.

## How it works

The game keeps the legs and torso apart: the legs have an 8-way direction
(`$FFD376`), and the torso has an angle (`$FFD46C`) that turns toward a target
angle (`$FFD46E`) a little each frame. Normally the target is the legs'
direction. `src/controls.c` hooks two instructions (listed in
`game/game.toml`): at `$1D908` it replaces the target with the stick or mouse
angle, and at `$DC16` it keeps the legs on the current d-pad while B is held.
The mouse position becomes a screen point, and the mech's screen position
comes from its world position minus the camera (`$FFCA86`/`$FFCA88`).
`lib-patches/segagenesisrecomp/0003-title-input.patch` lets the game add
WASD and the mouse buttons to player 1's input.
