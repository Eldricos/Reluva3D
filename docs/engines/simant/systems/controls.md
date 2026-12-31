# SimAnt: controls

> **Status:** done · **Code:** `src/engines/simant/controls.cpp` · **Checked against:** the program running in Reluva · **Confidence:** confirmed for the menus' keys, from the code for the ant's

## Overview

The game has no settings for its keys: they're fixed in its program. Game
Controls lists them, and Reluva gives the program the key or button it knows
for whatever the player has bound.

## How it works

### The game's keys

From its accelerator table (resource 705), and its keyboard routines
(1:0de6, 1:0e8c, 1:8562, 1:3360).

| Keys | What they do |
|---|---|
| Left button | Select, move, press |
| Right button | The menu of what an ant can do |
| Space, Insert | The left button, where the pointer is |
| Arrows | Move the pointer |
| Backspace | Centre on the yellow ant |
| Shift+Backspace, Home | Go to the yellow ant |
| 1, 2 | Recruit 5 ants, or 10 |
| Ctrl+2 | Recruit all |
| 3, 4 | Release half, or all |
| X | Exchange with another ant |
| 0 | The alarm scent, on or off (1:88bc) |
| Shift+0 to Shift+4 | Pause, Slow, Normal, Fast, Ultra |
| Ctrl+Y, Ctrl+5 to Ctrl+7 | Yard, House, Strategic, Graphic |
| Ctrl+8, Ctrl+9, Ctrl+0 | Surface, Black Nest, Red Nest |
| Ctrl+E, M, B, C, H, I, T | Edit, Map, Behavior, Caste, History, Info, Status |
| Ctrl+arrows | Scroll the edit window |
| Ctrl+Z | Zoom the edit window |
| Ctrl+P | Move the window with the arrows |
| Ctrl+F6, Ctrl+F4 | Next window, close it |
| Ctrl+N, L, S, A, Q | New, Load, Save, Save As, Quit |
| Ctrl+G, J, K | AutoTrack, Music, Sound Effects |
| F1 | Help |
| Shift+F1, Delete | The help pointer, on or off (1:0de6) |
| Escape | The help pointer off |

The keypad's digits do as the others. Keys not in Game Controls go to the
program as they are: Alt with a menu's letter, and the rest.

## In Reluva

`src/engines/simant/controls.cpp` lists the controls and the program's key
for each; what the player has bound reaches it as
[every such program's](../../../common/x86/win16-host.md#how-it-works) does.

- The program looks at Shift and Ctrl as they are when it comes to a key,
  so a control is held for a while.
- A key taken from a control does nothing, unless it's given to another.
- **In a menu, a dialog or a box for text** every key and button is itself,
  so a save's name can be typed whatever is bound. The keyboard and mouse
  work there, not a controller.
- The pointer and scrolling repeat while held, as a keyboard repeats.
- **Pause/Break** pauses all of it, menus and help too, once Manual Pause is
  on in Game Settings. The game's own Shift+0 stops only the ants.

## Sources and checks

- **Where the facts come from:** the program's tables and code, at the
  addresses above; the names of the routines are in its `SIMANTW.SYM`.
- `simant.unit.controls`, and the `controls` step of the
  [game-files test](../TESTING.md#the-game-files-test).

## Open questions

- What the ant's keys do in a few states, as a queen or as the spider:
  [UNCONFIRMED.md](../UNCONFIRMED.md).
