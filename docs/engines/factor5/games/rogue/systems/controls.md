# Rogue Squadron 3D: controls

> **Status:** partial · **Code:** `src/engines/factor5/host/` · **Checked against:** the retail `Rogue Squadron.EXE`, version 1.3: its code, and its memory read as it ran in Reluva · **Confidence:** confirmed, unless marked

## Overview

The game reads the keyboard, the mouse and one controller through
DirectInput, each frame, and adds up what they say. What each key, button
and axis does is the pilot's own, kept in the pilot's file and changed in
the game's *Controls* menu. Reluva passes the player's inputs on as they
are, and leaves the choices to the game, but for the actions the player
sets in the launcher's *Game Controls*.

Addresses are release 1.3's.

## How it works

### The mouse

Read at `0x585b80` into `0x7041f0`: how far it moved across, down and by
its wheel since the last reading, then its buttons, and a byte that says
there's something new (`0x7041fd`). The game never asks Windows where the
pointer is.

- **In a menu with a pointer** (`0x658784` is 1) the game adds the
  movement to a position of its own (`0x6587e0`, `0x6587e4`) and keeps it
  on the screen (`0x4e95c8`). It also puts the pointer where it likes: at
  571, 109 as the menus open.
- **In flight** (`0x658784` is 0) the movement steers. It's divided by the
  pilot's mouse sensitivity and kept between -1 and 1 (`0x466ae7`).
- **In the menu in flight** there's no pointer: the mouse and the stick
  move the choice when they've gone far enough (`0x43e5a7`)
  *(from the code)*.

### The controller

The program looks for controllers as it starts (`0x585320`), sets their
axes to run from -1024 to 1024, and reads one of them into `0x7048c0`: the
one the registry's `JoystickGUID` names, or the first (`0x468f07`)
*(from the code)*.

### What does what

The setup in use is at `0x706c80`: the controller's five axes, then the
mouse's five, then the buttons and keys for each of 34 commands. Three
flags turn the devices on (`0x5f7fc8` the controller, `0x5f7fcc` the
mouse, `0x5f7fd0` the keyboard). It's a copy of the pilot's, which is in
the pilot's file, `PlayerProfiles\Player_NN.sav` (`0x4da20b`):

| Offset in the file | What's there |
|---|---|
| 0x226 | The controller's button for each command, 16 bits each: a bit for one of its buttons from the first, or from 0x1000 its hat's up, right, down and left |
| 0x26a | The mouse's button for each command, alike: left, right and middle are 1, 2 and 4 |
| 0x2ae, 0x2f2, 0x336 | Three keys for each command, DirectInput's codes |
| 0x37a | The controller's axes: 1 to 7 are X, Y, Z, the three turns and the hat |
| 0x384 | The mouse's axes, alike |
| 0x3ac | Six settings of the controller's: the first turns it on, the last is [force feedback](force-feedback.md) |
| 0x3b8 | Six settings of the mouse's: the first turns it on, the fifth is its sensitivity |

In memory the five lists of commands follow each other from `0x706ca0`,
in the file's order. A command is given while any of its inputs is held
(`0x46833e`), in flight alone.

### The commands

By the names the program has for them (a table at `0x603128`), and a new
pilot's keys (`0x603490`). The rest were seen by pressing each in flight.

| Number | Command | Keys |
|---|---|---|
| 0 | Menu in flight | Escape |
| 1, 2, 3 | Next camera, drop the camera, turn it | \`, Z, Tab |
| 4, 5, 6 | Seen from the front, from behind and near, from behind and far | F2, F1, F3 |
| 7, 8 | Up, down: in the menus | None |
| 9, 10, 11, 12 | Brakes, left brake, right brake, thrust | S, A, D, W |
| 13 | Fire | Space, Insert on the keypad, left Ctrl |
| 14 | Secondary weapon | Left Alt, right Alt, Enter on the keypad |
| 15, 16, 17 | Link the guns, roll, special | X, E, F |
| 18, 19 | Turn left, right | Left and Right; 4 and 6 on the keypad; J, L |
| 20, 21 | Pitch up, down | Down and Up; 2 and 8 on the keypad; K, I |
| 22 to 25 | Pan the camera left, right, up, down | None: the controller's hat |
| 26 to 29 | Fixed cameras: left, right, front, back | Delete, Page Down, Home, End |
| 30, 31, 32 | Seen from the left, the right, above | F4, F5, F6 |
| 33 | Seen from the cockpit | F8 |

30 to 33 have no names in the table. The *Controls* menu doesn't change 0,
4 to 8 or 30 to 33, by the front end's scripts *(from the code)*. The menu in flight
reads its own keys: Escape, Enter, Space and the arrows (`0x43e5a7`).

### In flight, or not

| Address | What it says |
|---|---|
| `0x70423c`, bit 0x2000000 | A level has been begun; it stays set in the menus after |
| `0x658784` | A menu has the pointer |
| `0x704d24` | Cleared as a level is loaded (`0x46a06b`). Bit 0 is the menu in flight open (`0x46b1c1`, `0x46b2e2`); bit 0x40, the mission ending (`0x46b037`) |

### A new pilot's setup

As a pilot is made, each device's setup is filled in from the game's
defaults (`0x4da5bb`, which asks `0x4dca88` for each value). They're those
its readme lists:

| | Controller | Mouse |
|---|---|---|
| Turn, climb, thrust | X, Y, Z | X, Y |
| Fire, secondary weapon | Buttons 1, 2 | Left, right |
| Thrust, brake | 3, 4 | |
| Special, link the guns | 5, 6 | |
| Roll, camera | 7, 8 | |
| Brake to the right, to the left | 9, 10 | |
| Sensitivity | | 150 |

Two things go wrong there, both the original's:

- **With no controller connected** the pilot has the controller off, and
  nothing set on it. Connecting one later changes nothing until the player
  sets it all up by hand.
- **The settings can be lost.** For all but a few of them, the routine
  that answers with a default (`0x4dcd3c`) first looks at a variable it
  never set, and gives nothing if its low byte is 0. An older stack
  address is there, so it goes by how deep the stack is. With the
  sensitivity lost, it's 0; no movement over no sensitivity isn't a
  number; and where the game keeps that between -1 and 1, it comes out as
  -1: a hard bank to the left, and a dive, with the mouse at rest.

## In Reluva

- **The stack** of each thread the program makes begins where Windows 2000
  and Server 2003 begin it
  ([windows.md](../../../../../common/x86/windows.md#where-a-threads-stack-begins)).
  The variable then holds an address that doesn't end in 0, and a new
  pilot has every setting.
- **A controller is always connected** (`GameProcess::setController`), at
  rest while the player has none. So every pilot has the defaults, and one
  picked up later works. A pilot from an older install that was made with
  none still has it off.
- **The menus' pointer** (`MenuPointer`) is brought to the player's by
  giving the game what's between the two as movement, again if it's lost
  as the game loads. The window's pointer is hidden and can leave the
  window.
- **In flight** the window holds the mouse, and its movement goes to the
  game as it is.
- **Controls set in the launcher** (`FlightControls`,
  `host/flight_controls.cpp`) work in flight. For an action bound to
  something else, the pilot's own key for it is pressed; with no key, the
  controller's button, or the mouse's. A stick or a trigger bound to a
  turn, a climb, the thrust or the brakes moves the pilot's axis for it,
  as far as it's pushed. What the pilot had for that action, and what's
  bound, doesn't reach the game as itself. Each frame reads the pilot's
  setup from memory, so a change in the game's menu counts at once.
- **The launcher's controls aren't synced** with the game's (Limited):
  each pilot has their own, and which one flies is chosen in the game.
  The pilot's file is left as it is.
- The player's controller is DirectInput's as for any hosted game
  ([joystick.md](../../../../../common/x86/joystick.md)): the left stick is X and
  Y, and A, B, X, Y, the shoulders, Back, Start and the sticks' clicks are
  buttons 1 to 10. The triggers together are Z, but the other way round:
  the game speeds up as Z falls, as a throttle pushed forward, and Reluva
  has the right trigger do that and the left one brake.

## Sources and checks

- **Where the facts come from:** the program's code at the addresses
  given; its memory, read as it ran; pilots' files made by it; and its
  readme, for the defaults.
- **The hard bank** was traced by stopping the program where it reads the
  variable. It held `0x145fc00` each time, the address of the caller's own
  frame, and with the stack 48 bytes lower it no longer ends in 0.
- **The commands** were tried in the first mission: the views, the turns
  and the climb by key and stick; and set in the launcher, a turn on a key,
  the climb on the stick's side, a view on a controller's button and the
  menu on Q, with Escape then doing nothing in flight and the menu's own
  keys as before.
- `factor5.unit.controls` checks the launcher's controls on a made-up
  pilot.
- **The triggers' ways** were seen in the first mission: the ship drew
  ahead of the camera with the right one, or with a stick bound to
  *Thrust*, and fell back to it with the left, or *Brakes*.
- `factor5.unit.player` checks the pointer; `factor5.unit.host` the
  registry; `common.unit.windows_xp` where a thread's stack begins.

## Open questions

- **Whether the original banks so** on some versions of Windows. Its
  threads' stacks would have to begin elsewhere again.
- **Escape on a controller:** none of its buttons opens the menu in flight
  by default. *Menu* can be given one in the launcher.
- **The rest of the pilot's file** isn't worked out.
