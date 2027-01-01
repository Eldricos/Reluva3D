# Galaxy Angel: controls

> **Status:** done · **Code:** `src/engines/ikusa/galaxyangel/host/controls.cpp`, `src/engines/ikusa/galaxyangel/host/player.cpp` · **Checked against:** the program, run in Reluva's x86 emulator · **Confidence:** confirmed unless marked

## Overview

What the keys and the mouse do in the game, and how Reluva gives it those of
the player's choice, a controller's too. The game has no settings for them.

## How it works

### The mouse

The left button does what's under the pointer, and goes on in the story. The
right one hides the text there, and a left click brings it back. In a battle
it calls off an order, and on a ship's icon opens
[the orders' menu](battles.md#ships-and-orders). The game draws its own
pointer.

### In the story

From the code (0x4233d0, 0x423710, 0x4246f3), each tried but those marked:

| Key | What it does |
|---|---|
| Enter | goes on, or takes the answer chosen |
| Ctrl, held | hurries: the text, its pages and the scene's waits go by by themselves, up to the next question |
| Space | hides the text, and shows it |
| Page Up | shows what was said before; again, the page before |
| Page Down | a page later, and out of it |
| Tab, Shift and Tab, arrows | go from answer to answer, the pointer going with them |

Ctrl counts only while the game's window is the active one (0x4246a7).

### Elsewhere

| Where | Keys |
|---|---|
| A movie | Esc leaves it (0x413380) |
| A chapter's title, and the pages like it | Enter, Esc or Space goes on (0x40c4d0) *(from the code)* |
| The saved games | Esc closes them (0x40e8e0) |
| The settings | Esc does nothing; 閉じる closes them |
| The pages with buttons | Tab and arrows go from button to button, the pointer going with them, and Enter presses one |
| The map of the ship | Tab and arrows go through the parts of the ship and the rooms of the one shown, and Enter shows that part or goes to that room (0x410a90) |
| A battle | [its own page](battles.md#the-other-keys) |

## In Reluva

`Controls` has every control above, in three groups: those that work
everywhere, the story's, and a battle's. Which of the last two counts goes by
[the screen shown](running.md#the-screens). Each is the key, or mouse button,
that the game knows. The player's own choice for it, in *Game Controls*, is
turned into that:

- A control's own key does nothing once it's been moved to another, unless it
  has been given to something else.
- A key that no control has goes to the game as it is.
- Two inputs for one control hold it till both are let go.
- The keyboard's Pause isn't passed on: in a battle P does the same, and it's
  Reluva's own *Manual Pause*.
- What's held is let go as a battle begins or ends, and as Reluva's window
  loses focus.

A controller works from the start:

| Input | Everywhere | In the story | In a battle |
|---|---|---|---|
| Left stick | the pointer | | |
| A, B | left and right button | | |
| X, Y | | Enter, Space | attack, special attack |
| D-pad | | up and down: answers | moves the view |
| LB, RB | | earlier and later text | the ship before, and after |
| LT, RT | | RT: Ctrl | the view further, and nearer |
| Right stick | | | turns the view |
| Left and right stick pressed | | | looks at the ship chosen; the map of all |
| Back | | | stops the clock |
| Start | Esc | | |

The stick takes the pointer across the picture in about a second and a half,
from wherever it is, and the game may have put it on a button.

`Player` passes the controls on each time the program looks for a message and
none waits, and after each frame, at most every five milliseconds unless the
player has done something.

## Sources and checks

- **Where the facts come from:** the code of version 1.00's `GA.exe`, at the
  addresses given.
- **How it was checked:** the keys not marked were pressed in
  `reluva-tool ikusa run -console`, and the picture looked at. In Reluva's
  window: Enter, Space, Ctrl, an arrow in a battle, the mouse, and a control of
  the story and one of a battle moved to other keys. `ikusa.unit.controls`
  gives each control to another key, and moves a made-up controller's sticks
  and buttons. No real controller has been tried.

## Open questions

- What Shift does besides turning Tab round: it's looked for in a battle too
  (0x417b4c).
