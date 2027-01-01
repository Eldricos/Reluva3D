# LEGO Chess: controls

> **Status:** done · **Code:** `src/engines/legochess/controls.cpp`, `src/engines/legochess/host/input_queue.cpp` · **Checked against:** the program running in Reluva, and its code · **Confidence:** confirmed unless marked

## Overview

The game is played with the mouse; its board also takes the keyboard. The
keys are fixed in its program: its Settings have three pages (Graphics,
Sound and Gameplay) and none is for keys. Game Controls lists them, and
Reluva gives the program its own key for whatever the player has bound.

## How it works

### The game's keys

Each was found in the code, and tried in the running program unless marked.

| Key | What it does | Where in the program |
|---|---|---|
| Left button | Everything: choose, press, pick up a piece | 0x453810 |
| Arrows | Move the marked square on the board, whichever side it's seen from | 0x40d544 |
| Enter | Choose the marked square, as a click on it | 0x40d489, 0x40f6ad |
| Shift+arrows | Rotate and tilt the board, once the view is unlocked | 0x40d51a, 0x404b80 |
| Tab | The pointer to the next of the buttons along the top, then to the board | 0x40d8d8 |
| F1 | Settings, in a game | 0x40d4d8 |
| Space | Skip a film, or a capture's scene | 0x448307, 0x4106ea |
| Escape | Leave the tutorial or the credits; a story or a lesson too *(from the code)* | 0x408647, 0x440662 |
| Delete | Delete the player chosen, once asked | 0x41490e |

- **The view is unlocked** by the round button in the middle of the top,
  whose name is *Rotate / tilt view*; pressing it again puts the board back
  (0x481d98). Its four arrows do as Shift and the arrows do.
- **Tab** puts the pointer at six places in turn (0x478120), passing over
  the view's button in some games (0x478114). Held, it goes on every ten
  frames.
- **An arrow is waited out:** the program moves the square, then stands
  still until the key is let go, in a loop that only asks for the key
  (0x4535c0). Shift and an arrow are not.
- **Escape doesn't close Settings,** and it's asked for in some forty places,
  not each tried.
- **The right button** is looked at in one place (0x4167b7). What for
  hasn't been worked out.

### Typing

A name, of a player or a saved game, is typed in a field drawn by one
routine (0x445af0) each frame while it's open. It turns the caret on or off
every 200 ms, and keeps the time of the last turn at 0x4823d4.

## In Reluva

- **While a field is open,** every key and mouse button is itself, so a
  name can be typed whatever is bound. A controller still does what it's
  bound to there. The field is known to be open by the caret's time, which
  Reluva only reads. In a program that isn't the release studied, every
  key is always itself.
- **A key taken from a control does nothing** unless it's given to another,
  and keys the program doesn't know aren't passed on.
- **A controller** moves the pointer with its left stick, across the
  picture in a second and a third. The rest of its inputs are in Game
  Controls.
- **The pointer** is where the program last put it until the mouse moves:
  a click after Tab is on the button Tab went to.
- **Letting go** of an arrow reaches the program in its loop because the
  emulator says when a key is asked for
  ([windows.md](../../../common/x86/windows.md), `keyAsked`).
- **Pause/Break** pauses all of it, once *Manual Pause* is on in Game
  Settings, but not in a network game ([network.md](network.md)).

## Sources and checks

- **Where the facts come from:** the program's code, at the addresses
  above; its `readme.txt` for F1.
- **How it was checked:** each key given to the running program and the
  pictures looked at: a pawn moved from e2 to e4 by the arrows and Enter
  alone, the board rotated and tilted, the tutorial left. In the app, the
  view turned by a key it was bound to, and a name with *a* and *z* in it
  typed while those were bound to Cancel and Skip.
- `legochess.unit.controls`, and the arrows in the `play` step of the
  [game-files test](../TESTING.md#the-game-files-test).

## Open questions

- Whether a real controller feels right: none was there to try
  ([UNCONFIRMED.md](../UNCONFIRMED.md)).
