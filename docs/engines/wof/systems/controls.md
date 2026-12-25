# Wheel of Fortune: controls

> **Status:** done · **Code:** `src/engines/wof/controls.cpp` · **Checked against:** the code, and the original's answers to its keys · **Confidence:** confirmed

## Overview

The game is played on the keyboard alone, and its keys are fixed in its
program. Game Controls lists them all, and any can be given another key, a
mouse button or a controller's input. Letters are typed.

## How it works

### The game's keys

What a key does depends on what's being asked
([playing.md](playing.md) has each question):

| Asked | Keys | Under, in Game Controls |
|---|---|---|
| What to do in a turn | F1 spins, F3 buys a vowel, F5 solves | Turn |
| Whether to use a free spin | Y, N | Free Spin |
| A name, the answer, the bonus round's letters | Letters; Return ends it; Backspace, Left and Delete take one back | Typing |
| Which champion, which prize | Up, Down, Return; F1 for someone not on the list | Lists |
| How many people | F1, F3, F5 | Players |
| Whether they're a returning champion | F1, F3 | Champions |
| Again, the champions, or leaving, after a game | A, Space, E | Game Over |
| To go on: the title, a round's start, after the last round | Any key | General |
| Nothing: something is being shown | End asks whether to leave, and End again leaves | General |
| A consonant or a vowel | Letters | |

### Keys as DOS gives them

The program asks DOS for each key (`int 0x21`, function 6, at `0x4d20` and
`0x4d3c`), so its rules hold *(confirmed)*:

- **Shift, Ctrl, Alt and the locks** are no keys by themselves, so they
  aren't "any key".
- **With Shift,** a letter, Space, Return and Backspace are as without it. A
  function key is another key, which the game doesn't know.
- **With Ctrl or Alt,** nothing is a key the game knows, nor is F11 or F12.
  Ctrl+M and Ctrl+H, which are Return and Backspace to DOS, aren't in Reluva.

## In Reluva

- `controls.cpp` gives the game the key it asks for in place of what the
  player has bound. Until they change something, every key is itself.
- **Each heading in Game Controls is a question's,** so F1 can be Spin in a
  turn, and One Player before it, and the two are changed apart.
- **A key taken from its control** is any other key: it goes on where any key
  does, and does nothing else.
- **A letter bound to a control** is a letter still, but where that control
  is used. Bound to Finish or Take Back a Letter, it can't be typed in names
  and answers.
- **A key held down** repeats, as on a PC. A controller's button counts once,
  and one held since an earlier question has to be let go first.
- **The mouse and controllers** do nothing until they're bound. Letters need
  a keyboard.
- **The screen still names the game's own keys,** as its pictures of them are
  the program's text.

### Pausing

- **Pause/Break,** once *Manual Pause* is on in Game Settings, and the
  window's losing focus stop everything: the seconds left, the wheel, the
  hostess, the tunes.
- **The screen is black** while a puzzle is being played, so that a pause
  gives no more time to think about it. Otherwise it's dimmed.

## Sources and checks

- **Where the facts come from:** the program's code, at the addresses given,
  and here and on [playing.md](playing.md).
- **With Shift, Ctrl and Alt,** keys were pressed in the original in DOSBox:
  each alone on the title, then Shift+F1 there; at the question of how many
  play, F1, F3 and F5 with one or another; in a name, Shift+A, Ctrl+D, Alt+E,
  Shift+Backspace, Shift+Return, Ctrl+H and Ctrl+M. So were the locks, F11 and
  F12 on the title.
- `wof.unit.controls` checks every control with a key, a mouse button and a
  controller's button, and that the game's own keys are themselves whatever is
  asked. What was tried in the real program is in
  [TESTING.md](../TESTING.md#last-checked).

## Open questions

None.
