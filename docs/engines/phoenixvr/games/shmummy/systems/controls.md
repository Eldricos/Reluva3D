# The Mystery of the Mummy: the controls

> **Status:** partial · **Code:** `src/engines/phoenixvr/controls.cpp`, `src/engines/phoenixvr/phoenixvr.cpp` · **Checked against:** game.exe's code; the scripts' calls; the controls' unit tests; the launcher's Game Controls under Xvfb · **Confidence:** confirmed unless marked

## Overview

The game is played with the mouse: it moves the pointer, which turns
the view at the screen's edges ([panorama.md](panorama.md)), and either
button clicks. Its keys do little: Esc and the space bar skip a movie,
and two keys the scripts tie to warps. It has no controls menu, so in
Reluva every control is the launcher's to bind (*Game Controls*), to any
key, mouse or controller input.

## How it works

What the game reads as it plays, in its state 0 (0x427419):

| Control | What it does | Where from |
|---|---|---|
| The mouse's movement | Moves the pointer; at the edges, the view turns | 0x437dc0, [panorama.md](panorama.md) |
| Left or right button | Clicks: a hot spot, a menu's button, an item | Either is taken (0x437dc0) |
| Right button | Also undoes a cell of level 5's grid | [puzzles.md](puzzles.md) |
| Esc, space bar | Skip a movie | 0x43c97c, keys 27 and 32 ([movies.md](movies.md)) |
| A | Level 2's slider: goes past it to `warp2enigma1.vr` | `Set_Jump_Key(_KEY_A, ...)` ([interpreter.md](interpreter.md)) |
| S | Level 4: goes to `warpCAG.vr`, from the level's start | `Set_Jump_Key(_KEY_S, ...)` |

The game keeps every key's state (0x43f790), but in state 0 reads only
the jump keys and the filter's key (0x43ec36), and no script sets a
filter key (`Set_Filter_Key` is in none of the scripts). The arrows, the
number pad's + and −, M, V and I are read only in the developer's states,
which a code typed on the keys reaches
([panorama.md](panorama.md#the-developers-mode)); Esc there ends the
script.

## In Reluva

`playActions()` declares the controls for Game Controls, in the context
`play`:

| Action | Default | Gives the game |
|---|---|---|
| Pointer Left, Right, Up, Down | The left stick | The pointer moved 480 units a second at full tilt, beside the mouse's own movement |
| Click | Left button, controller A | The left button |
| Right Click | Right button, controller B | The right button |
| Skip Movie (Esc) | Esc, controller Start | Esc: a movie skipped, or the key |
| Skip Movie (Space) | Space bar | The space bar: a movie skipped, or the key |
| Skip Level 2's Slider (A) | A | The A key |
| Level 4's Jump Key (S) | S | The S key |

In a fair session the two jump keys do nothing
([achievements.md](achievements.md#cheats)).

`Controls` turns them into what the game reads, from any input:

- **The mouse's movement** still moves the pointer, unless a binding takes
  that direction of it (`motion:x-` and the like); then only the action
  does.
- **A key or button bound to an action** no longer reaches the game as
  itself; one no action has does, as the developer's keys do. So the A key
  bound away from its action is the game's A again, as the game had it.
- **A button pressed and let go between two steps** counts as held in the
  step, as the game's window takes it (0x437dc0).
- **What's done over a movie** but its skip, the pointer's moves and the
  buttons, isn't kept for after it; the keys are, so none is left held.
- **On losing focus** everything held is let go.

`nativeControls` is `kLauncherOnly`: there's no menu of the game's own to
keep in step. One player, and no joystick events read: the controllers
are read as the launcher's polled pads (`System::readGamepad`).

## Sources and checks

- **Where the facts come from:** game.exe's input code at the addresses
  above; every script of the game searched for `Set_Jump_Key` and
  `Set_Filter_Key`.
- **How it was checked:** `phoenixvr.unit.controls`: the actions and
  their tokens, the defaults, a controller's stick and buttons and its
  going away, the controls remapped to other keys and to the mouse's
  movement; the launcher's Game Controls run under Xvfb
  ([TESTING.md](../TESTING.md)).
- **The pointer's speed** from a stick, 480 units a second, is Reluva's
  own: the game reads no controller.

## Open questions

None.
