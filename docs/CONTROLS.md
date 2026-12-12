# Controls

The original controls still work: the d-pad (or left stick) walks the mech.
The torso turns toward the walking direction first, then the legs follow.
Holding B keeps the legs walking the same way while the d-pad aims the torso.

Two modern options are in the Esc menu under **Controls** (saved to `controls.ini`):

| Option | Default | What it does |
|---|---|---|
| Right stick aims the torso | On | Dual-stick play. Left stick walks the legs, right stick points the torso (and the guns). Let go and, after half a second, the torso turns back to the legs. |
| Mouse and WASD | Off | WASD walks the legs, the mouse cursor aims the torso. Left / right / middle click are A / B / C. The cursor becomes a crosshair. WASD works only while player 1 uses the keyboard, and skips any of W, A, S, D bound to a button. |

The keyboard and pad bindings from the launcher still apply as well.

## Rebinding in game

Press **Esc** in game for the menu, then **Input**:

| Row | What it does |
|---|---|
| Player 1 uses | None, keyboard, gamepad, or both |
| Controller type | 3-button or 6-button Genesis pad (BattleTech uses 3-button) |
| Stick deadzone | How far the left stick moves before it counts (5-90%) |
| Keyboard keys | One row per Genesis button. Select it, then press the key. Esc or any pad button cancels, Delete clears. F1-F12 are kept for the game's own shortcuts. |
| Gamepad buttons | The same for player 1's pad: press a button, or push a stick or trigger. Esc cancels, and so does waiting 5 seconds (for a Steam Deck with no keyboard). Delete clears. |
| State buttons | Save state, Load state and Rewind on player 1's pad. Select one, then press the button. That button then does only this, not a Genesis button. Esc or waiting 5 seconds cancels, Delete unbinds. **Unbind all three** frees them for the game. |
| Reset player 1 controls | Back to the defaults, state buttons included |

A key or button that another Genesis button already uses is swapped: that
button gets the old one. Binding a Genesis button to a pad button that a
state button uses unbinds the state button.

Save and load start unbound, so LB and RB are free for the game (earlier
versions used them; Reset player 1 controls or Unbind all three drops them
from an existing `settings.ini`). Rewind starts on Back + right stick click.
States are always in the menu's **System** page; on a keyboard F7 opens the save states and F8 rewind.

Changes take effect at once and are saved to `settings.ini`, the same file
the launcher uses, so the launcher shows them too.

With the menu open, the pad's d-pad moves, A selects and B or Start goes back.
The menu opens with Esc on the keyboard, or with **Back + Start** together on
a controller (Back is View / Select / the ⧉ button on a Steam Deck).

**Video** also has **Integer scaling** and **Skip the launcher** (start with
`--launcher` to get the launcher back; on Android, tap **Open launcher**).

On a phone, swipe the menu up and down to reach every page.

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
