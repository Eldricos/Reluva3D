# Star Wars: Starfighter: controls

> **Status:** partial · **Code:** `src/engines/starfighter/host/controls.cpp`, `src/engines/starfighter/host/control_maps.cpp`, `src/engines/starfighter/host/registry.cpp` · **Checked against:** the retail program, English (US) 1.0, running in Reluva's x86 emulator · **Confidence:** confirmed unless marked

## Overview

The game has no controls menu of its own. Its *Options* are sound, saving,
codes and the defaults. The keys and buttons were chosen in another
program, `Mapper.exe`, which left them in the registry; Reluva's *Game
Controls* does that instead.

## How it works

### The controller maps

What each input does is in the maps, text files `*.ctrl` in `resource.pak`:
console commands for the keys, and a table for a controller's buttons.
The main library keeps those loaded in a stack, the top one in force
(`CControllerMapper`, `LECGame.dll`; `PushMap` at 0x10082ef6, `PopMap` at
0x10082ffd).

| Map | In force |
|---|---|
| `default`, and a pilot's own: `vana`, `nym`, `reti`, `rhys`, `greg` | In flight; also during the logos, and for some seconds as a mission loads |
| `menu`, `confirm`, `unlock` | The pause menu, a question, an unlocked item |
| `trigger` | *Press Any Key*, the briefing's *Continue*, and under the Flash menus, which read the keys themselves |
| `noinput` | Scenes, and the change from one map to another |
| `credits` | The credits |

- The maps of flight, and the credits', name their keys `progkey_0` to
  `progkey_22`, and take the buttons by the PlayStation 2's names.
- The menus' maps name theirs outright: Enter, Space, the arrows. Changing
  the player's keys doesn't change the menus.
- Esc ends a logo whatever key pauses.

### The keys

`progkey_…` in the registry's `InputDevices` is a DirectInput code, 255 for
none, read once as the program starts (`Europa.exe`, 0x43fd28). `Mapper.exe`
sets 20 of the 23.

The commands are those of `default`.

| Number | Command | The readme's name | As installed |
|---|---|---|---|
| 0 | `beginfireweapon` | Fire Lasers | Space |
| 1 | `beginautotarget`, `endautotarget` | Manual Target | X |
| 2 | `autotarget` | Auto Target | D |
| 3 | `beginsecondaryfire` | Fire Secondary | C |
| 4 | `beginzoom` | Zoom | Q |
| 5 to 8 | The wingmen's `right`, `up`, `left` and `downbuttonpressed` | Report In, Attack Target, Defend Target, Cover Me | 1 to 4 |
| 9 | `beginfireweapon` again | | None |
| 10, 12 | `beginbrake`, `beginboost` | Brake, Boost | S, W |
| 11 | In no map | | None |
| 13 | `os_raisepausemenu` | Pause | Esc |
| 14 | `toggleplayerview` | Change View | \` |
| 15 | `autolevel` | Roll Modifier | Numpad 0 |
| 16 | `SetExpertMode`, in `reti` alone | | None |
| 17, 18 | `keyJoyX` | Turn Left, Turn Right | Left, Right |
| 19, 20 | `keyJoyY` | Pitch Down, Pitch Up | Down, Up |
| 21, 22 | `keyJoyZ` | Roll Right, Roll Left | R, E |

- The pilots' maps differ: `nym` has 0 and 4 the other way round, so the
  Zoom key fires; `vana`, `nym` and `reti` have 9 fire the secondary
  weapon; `vana` has no 15. `greg` has most of them elsewhere, and looks
  like a developer's own *(inferred)*.
- **Up pushes the nose down**, and Down pulls it up, though the readme has
  them as Pitch Up and Pitch Down. The mouse and a stick pushed forward do
  as Up does.
- The readme says the keyboard steers only when no controller is
  connected. In Reluva it steers with one too.

### The mouse and a controller

- In flight the mouse steers. Its left, right and middle buttons are to the
  game buttons 0, 1 and 2, the same as a controller's.
- `btn_…` in the registry is the number of the button for each of the
  PlayStation 2's names, 255 for none. As installed: X, fire, is 0; O,
  secondary, 1; R2, boost, 2; L2, brake, 3; the right stick's press, Roll
  Modifier, 4; Down, *Cover Me*, 5; Right, *Report In*, 6; R1, zoom, 7.
- `AxisYaw` and `AxisPitch` are the axes that steer, 0 and 1. `AxisRoll`
  set to 3 didn't roll the ship by a controller's right stick; which number
  would isn't known.

## In Reluva

| File | What's in it |
|---|---|
| `src/engines/starfighter/host/controls.cpp` | The 20 actions; the player's bindings made the game's keys, sticks and mouse |
| `src/engines/starfighter/host/control_maps.cpp` | Which map is in force |
| `src/engines/starfighter/host/registry.cpp` | The keys written where the game reads them |

- An action's first key is given to the game as its own. If two actions
  have the same key, or the action has none, or only one with Ctrl, Shift or
  Alt, the game is given a code no keyboard sends. The game takes those
  (tried: 0x59 to 0x5b, 0x6a and 0x78).
- Every other input presses the action's key: a second key, a mouse's or
  controller's button, the wheel, a trigger past half way. A press lasts
  50 milliseconds at least, so that a turn of the wheel is seen.
- A stick or the mouse's movement on one of the four steering actions
  steers as itself, by as much as it's moved, turned to that action's
  direction. On any other action it's a button.
- In flight a controller's and the mouse's buttons reach the game only as
  the actions they're bound to. In its menus they reach it as they are.
- Flight is told from menus by the map in force. The three calls that put
  one in force go by a few instructions of Reluva's, which note the map.
  With another `LECGame.dll` they're left alone, and only the actions' own
  keys work.
- What's held as flight starts does nothing until it's let go.
- A controller connected after the start presses the keys with its sticks,
  as the game doesn't look for one again *(inferred)*.

## Sources and checks

- **The commands and keys:** the maps and `controllers.con` in
  `resource.pak`, the readme (`Install/readme.txt`), the installer's
  script, and the names of the values in `Mapper.exe`.
- **The maps in force:** disassembly of `LECGame.dll`, and each change
  printed in a run from the logos into mission 1, its pause menu and back.
- **Runs, December 2026**, in mission 1 without a window, the pictures
  looked at by eye:
  - Up, the mouse and a stick forward each held from the same moment of
    flight: the ground fills the view; with Down, the sky;
  - Left held with a controller connected turned the ship as the stick did;
  - `btn_start` set to 1, then 2: the mouse's right and middle buttons paused.
- **In Reluva's window**, on a made-up display with real key presses: fire
  moved to F, turning to J, pausing to the middle button.
- **Tests:** `starfighter.unit.controls`, and `starfighter.gamedata.play` with the
  game itself: a mission paused by a mouse button bound to it, and not by
  Esc, bound to something else ([TESTING.md](../TESTING.md)).
- **Not checked:** a real controller in the hand; the pilots' own maps; the
  secondary weapon, which mission 1 doesn't have.
