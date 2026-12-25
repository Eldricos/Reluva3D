# Paganitzu: keys, menu and codes

> **Status:** done · **Code:** `src/engines/paganitzu/ui/menu.cpp`, `src/engines/paganitzu/ui/controls.cpp` · **Checked against:** the original running · **Confidence:** confirmed unless marked

## Overview

While a room is played, a few keys do more than move Al: a menu, a pause and
giving up a life. The menu also takes three-digit codes. The title has a
[menu of its own](title.md#the-title). The parts are alike but where it says
otherwise. Addresses are in Part 1's `paga1.002`, 1.01.

## How it works

### Keys

The game takes over the keyboard's interrupt and keeps a flag for each key
it knows, set while the key is down (`0fb9:0004`). It looks at them once in
each half of [a pass](game-loop.md#a-pass-and-its-two-halves).

| Key | What it does |
|---|---|
| Arrows | Move Al |
| F1, Esc | The menu |
| P | Pause, until Enter, Space or Esc *(from the code)* |
| F6 | Gives up a life and starts the room again. In the [other world](al.md#the-other-world) of Part 3 it goes back, and costs none |
| Enter, Space | The same, once Al is dead. In Part 2 they also put down an [amulet](al.md#part-2s-amulets) |
| Ctrl, Alt and Del together | Leaves the game *(from the code)* |

A message goes away at Enter, Space or Esc, or by itself after its time.

### The joystick

Where the player asked for one, the title first has it held still, and takes 20
to each side of where it stands as its limits (`0000:59c3` in `paga1.001`). The
arrows then don't move Al.

| | Part 1 | Part 2 | Part 3 |
|---|---|---|---|
| First button | The menu | Puts down an amulet | |
| Second button | The menu | The menu | The menu |
| First button, once Al is dead | Starts the room again | The same | The same |

In the menu up and down move, and either button chooses; either also closes a
message. In the title's menu the first chooses, and the second does as Esc.
Parts 2 and 3 are *(from the code)*.

### The menu

At `0986:00c9`. The game stands still behind it.

| Item | What it does |
|---|---|
| Save, restore | One of five [saved games](../formats/saves.md) |
| Help | The keys: message 30, 228 in Part 2 or 219 in Part 3 |
| Sound | Asks whether to have sound |
| Restart | Asks, then starts a new game in room 1 |
| Quit | Asks, then goes to the title |
| Return | Goes on, as Esc does |

The questions have two answers, changed with Up, Down or Tab. When Al is
dead, the menu opens on *restore*.

A saved game's place turns white once chosen. If it can't be written or read, an
error takes the place of the advice beside the list, and another can be chosen
(`0000:7350`, `0000:7394`). *(from the code)*

A saved game keeps the room as it is, half steps and all, but not the codes
in use, the sound or the joystick.

### Codes

Ctrl, A and L held together in the menu, unless Al is dead, ask for a
three-digit code, typed on the row of digits. The menu adds 100 to it, and the
game compares the sum (`0000:6b23`), so the numbers in the program are 100
higher than what's typed:

| Typed | In Part 3 | What it does |
|---|---|---|
| 701 to 720 | 801 to 820 | Starts room 1 to 20. The score and lives stay |
| 325 | 425 | 99 lives |
| 642, 643 | 742, 743 | Al can't be killed by creatures; he can again |
| 822, and 723 or 823 | 922, 923 | [Points](score-and-lives.md#points) are doubled; no longer: 723 in Part 1, 823 in Part 2 |
| 589 | 689 | The ending |

Part 3 compares what's typed as it is (`0000:7cb0`).

Codes last until a new game, and in Part 2 until the
[scene](ending.md#part-2s-middle-scene) after room 10. Any other number does
nothing. The wall of room
16 kills in spite of 642 *(from the code)*.

## In Reluva

`Menu` has the menu, and `Controls` the keys. The game has no list of its own
to change them in, so Game Controls does, with these to start with:

| Action | Keys | Controller |
|---|---|---|
| Up, Down, Left, Right | The arrows | D-pad, left stick |
| Game Menu | F1, Esc | Start, right button |
| Pause | P | Back |
| Give Up a Life and Start the Room Again | F6 | Top button |
| Start the Room Again Once Dead | Enter, Space | Bottom button |
| Put Down an Amulet, in Part 2 | Enter, Space | Bottom button |
| Menu Up, Menu Down | The arrows | D-pad, left stick |
| The Other Answer | Tab | |
| Select, or Close a Message | Enter, Space | Bottom button |
| Go Back, or Close a Message | Esc | Right button |

- **A controller plays as the joystick does:** what goes sideways counts before
  up and down, and a stick only past a fifth of its way.
- **Ctrl, A and L, and a code's digits** are the keyboard's own and can't be
  moved. The digits of the number pad do as well.
- **A press is never missed.** The original doesn't look at F1, Esc, P or F6
  while an arrow is down (`0000:29cb`), and misses a press too short for its
  half.
- **The story, the title and its pages** take the same keys. Any key turns a
  page where the original's does.
- **"Saving" and "Loading"** stay for 0.15 seconds, or nobody would see them.
- **Ctrl, Alt and Del** do nothing.

## Sources and checks

- **Where the facts come from:** `paga1.002` at the addresses above;
  `paga2.002`, whose codes are at `0000:7eb7`; and `paga3.002`, at
  `0000:7cb0`.
- **How it was checked:** in the original, the menu was used to load and save
  about 70 made-up games; codes 712, 325, 822, 642 and 589 were typed. 643 and
  723 were only read in the code *(from the code)*. In Part 2 about 60 more
  games were loaded and saved, and 703, 714, 325, 642, 822, 823 and 589 typed;
  643 was only read there too. In Part 3 about 70 were loaded and saved, and 689
  typed; the other codes were only read *(from the code)*.

## Open questions

None.
