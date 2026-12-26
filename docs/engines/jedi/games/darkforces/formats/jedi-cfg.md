# Dark Forces: the settings (`JEDI.CFG`)

> **Status:** partial · **Code:** `src/engines/jedi/formats/settings.cpp` · **Checked on:** five files the original wrote, and what it starts with where there's none · **Confidence:** confirmed unless marked

## Overview

What the player has set in the game's *Configuration* menu
([menus.md](../systems/menus.md#configuration)) and in `INSTALL.EXE`: how much
is drawn, the volumes, and the keys. It's beside `DARK.EXE`.

## Layout

258 bytes: a header, and four parts one after another. In `DARK.EXE`:
`0x12dd0` writes it, `0x12efe` reads it. All numbers are of 4 bytes unless the
size says otherwise. A switch that's on is all bits set, or 1 where marked.

### Header

| Offset | Size | Field |
|---|---|---|
| 0 | 3 | `CFG` |
| 3 | 1 | 100: the version |
| 4 | 4 × 4 | The four parts' sizes: 60, 37, 84 and 57 |

With any other header the file isn't read.

### First part: the settings

| Offset | Size | Field | At first |
|---|---|---|---|
| 20 | 1 | Not known | `0xcf` |
| 21 | 4 | The view moves with each step: a switch *(from the code)* | On |
| 25 | 4 | Status display: a switch | On |
| 29 | 4 | Graphic detail, from 0, the most, to 2 | 0 |
| 33 | 4 | Ship detail, from 0, the most, to 3 | 0 |
| 37 | 4 | Screen size, from 0, the largest, to 9 | 4 |
| 41 | 1 | The keyboard is used: a switch *(from the code)* | On |
| 42 | 1 | The mouse is used: a switch, on while its sensitivity isn't 0 | On |
| 43 | 1 | The joystick is used: a switch | Off |
| 44 | 4 | The game's sound volume, to 127 | 127 |
| 48 | 4 | The game's music volume, to 127 | 100 |
| 52 | 4 | Mouse sensitivity, 0 to 9 | 5 |
| 56 | 4 | Gamma correction, 0 to 4 | 0 |
| 60 | 4 | Super shield: a switch, 1 for on | Off |
| 64 | 4 | How many sounds play at once: *Number of Digital Channels* | 8 |
| 68 | 4 | *Automatically Mount Weapon*: a switch | Off |
| 72 | 4 | The cut scenes' sound volume, to 127 | 127 |
| 76 | 4 | The cut scenes' music volume, to 127 | 127 |

### Second part

37 bytes at 80, which the program writes and passes over when it reads.

### Third part: the joystick

21 numbers at 117. The first is 1 where there's a joystick, the second its
type, and the last says that it has been set up; the others are what was
measured then *(from the code)*.

### Fourth part: the controls

| Offset | Size | Field |
|---|---|---|
| 201 | 25 | The keyboard's: a scan code for each action below, 0 for none |
| 226 | 16 | The joystick's: what does each of 16 other actions |
| 242 | 16 | The mouse's: the same |

What does an action, on the joystick, is 0 for nothing, 1 for across, 2 for up and
down, 3 to 6 for a button, 7 to 10 for one clicked once, 11 to 14 for one clicked
twice, and 15 and 16 for a joystick's hat, across and up and down. On the mouse it's
0 for nothing, 1 and 2 for where it has gone, across and up and down, 3 and 4 for how
fast it goes, the same ways, and 5, 6 and 7 for the left, the right and the middle
button *(from the code)*.

The actions of the two (`0xe630a`, `0xe62ea`) *(from the code)*, with what does them at first. They aren't
alike:

| | The mouse's | At first | The joystick's | At first |
|---|---|---|---|---|
| 0 | Turning | 1 | Turning | 1 |
| 1 | Walking | 4 | Walking | 2 |
| 2 | Forward | 6 | Stepping aside, in strafe mode | 1 |
| 3 | Backward | | Stepping aside, always | 15 |
| 4 | Stepping aside, in strafe mode | 3 | Crouch | 10 |
| 5 | Crouch | | Nudge | 4 |
| 6 | Nudge | | Jump | 14 |
| 7 | Jump | | Centre the view | |
| 8 | Centre the view | | Strafe mode | 4 |
| 9 | Strafe mode | 7 | None | |
| 10 | None | | Fire primary | 3 |
| 11 | Fire primary | 5 | Fire secondary | 5 |
| 12 | Speed mode | | Speed mode | |
| 13 | Slow mode | | Slow mode | |
| 14 | Looking up and down | | Looking up and down | 16 |
| 15 | Turning the head aside | | Turning the head aside | |

Beside each the program has a byte of its own, not in the file, that says when it counts: on foot, in strafe
mode and so on. For the mouse's 14 and 15 and the joystick's 15 it's never, whatever the file says.

The keyboard's actions, by their place and in `INSTALL.EXE`'s words, with the
keys they have at first:

| | Action | Key | | Action | Key |
|---|---|---|---|---|---|
| 0 | Turn right | Right | 13 | Nudge | Space |
| 1 | Turn left | Left | 14 | Jump | X |
| 2 | Forward | Up | 15 | Centre the view *(from the code)* | Keypad 5 |
| 3 | Backward | Down | 16 | Strafe mode | Alt |
| 4 | Speed mode | Left Shift | 17, 18 | Not known | None |
| 5 | Slow mode | Caps Lock | 19 | Not known | Down |
| 6 | Fire primary | Ctrl | 20 | Not known | Up |
| 7 | Fire secondary | Z | 21 | View up | Page Down |
| 8 | Strafe right | `.` | 22 | View down | Page Up |
| 9 | Strafe left | `,` | 23 | Not known | Left |
| 10, 11 | The same, in strafe mode *(from the code)* | Right, Left | 24 | Not known | Right |
| 12 | Crouch | C | | | |

## In Reluva

- `parseSettings` and `GameSettings::encode`
  (`src/engines/jedi/formats/settings.h`) read and write it. A number past its
  range is taken as the nearest in it, and what isn't a setting of the
  menu's goes back as it came.
- `PlayerFiles` keeps it as it does the agents
  ([darkpilo-cfg.md](darkpilo-cfg.md#in-reluva)).
- The missions go by the keys, the mouse's sensitivity and buttons, and the
  sound's volume (`src/engines/jedi/game/mission_controls.h`), and by all of the first part but its first byte,
  whether the keyboard is used, and how many sounds play at once
  ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#by-choice)). A controller stands in for the joystick
  (`src/engines/jedi/game/joystick.h`).
- `SettingsBindingAdapter` (`src/engines/jedi/game/control_sync.h`) keeps the keys and the mouse's buttons in step
  with the launcher's *Game Controls*, where the player asks for it. `INSTALL.EXE` gives a control one key and one
  button, and writes the keys of 0 to 3 at 10, 11, 19, 20, 23 and 24 as well; so does this. Keys that the game
  itself fixes, two for one control, and one for two controls are refused.

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the addresses given; files
  written by the original before and after each row of its menu was
  changed; and `INSTALL.EXE`'s own screens, opened on a file where every
  action had another key, which shows which is which.
- **How it was checked:** every row changed in Reluva, and the file opened
  in the original, whose menu showed the same, but for the joystick, which it
  turns off where there is none
  ([menus.md](../systems/menus.md#the-joystick)). The same keys pressed in both
  menus wrote the same settings. And `jedi.unit.player_files`: whole, cut
  short at each byte, damaged, and with numbers out of their ranges.
