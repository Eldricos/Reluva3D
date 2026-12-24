# Star Wars: Starfighter: running the game's own code

> **Status:** partial · **Code:** `src/engines/starfighter/host/game_process.cpp`, `src/engines/starfighter/host/registry.cpp`, `src/engines/starfighter/tools/host.cpp` · **Checked against:** the retail program, English (US) 1.0, running in Reluva's x86 emulator · **Confidence:** confirmed unless marked

## Overview

The retail `Europa.exe` and its libraries run in the x86 emulator, with
Windows and DirectX stood in for ([PLAN.md](../PLAN.md#decisions)): from
the launcher, on a thread of their own, and from `reluva-tool starfighter
host`, with no window.

## How it works

### Loading

- `Europa.exe` goes to 0x400000 and has no relocations. Every library of
  the game's asks for 0x10000000, so all but the first move, and one of
  them would take the program's place: it's kept from them until the
  program is loaded.
- Each file is loaded after the libraries it imports, and the libraries
  start in that order. `mss32.dll` goes first; only `LECMiles.dll` needs it.
- `LECMiles.dll` and `LECDXInput.dll` aren't imported. The program loads
  them by the names in the registry, from `ClassLibs`.
- What the game's folder is to the program: `C:\Game`. What it writes goes
  to a folder of Reluva's, and is read back from there first.

### The registry

Under `HKEY_LOCAL_MACHINE\SOFTWARE\LucasArts Entertainment Company LLC\Star
Wars Starfighter\1.0`, as the installer's script (`setup.inx`) writes it.
`registry.cpp` has every value; the ones that matter most:

| Key | Values |
|---|---|
| (root) | `GameDir`, `ClassLibs`: the game's folder; `Packages`: the packfiles to open; `GameArc`: the game's description |
| `InputDevices` | The input library and its classes; `progkey_0` to `progkey_22`, DirectInput's key codes; `btn_…` and `Axis…`, the joystick's, 255 for none |
| `Renderers` | Which to use; under each, its library and class, and `DefaultWidth`, `DefaultHeight`, `DefaultColorDepth` |
| `Sound`, `Streaming`, `Music` | The sound classes, and the folders streamed from |
| `UI`, `Video` | The menus' Flash file and language, the movies' folder |

A class is named `library, number`; `, number` alone is one of a library
already loaded. The size to draw at is the caller's choice; the rest is as
installed. The OpenGL renderer's values are left out, as nothing chooses it.

The program itself writes under the same path of `HKEY_CURRENT_USER`: its
console's place and history, `userbutton1` to `userbutton12`, and the
renderer it used.

### Input

- The program reads the keyboard, the mouse and one controller through
  DirectInput 8. The keys are in its readme (`Install/readme.txt`), and
  match `progkey_…`.
- In flight the mouse steers too, and its left button fires.
- With a controller connected as it starts, it no longer steers by the
  keyboard, as its readme says.
- Esc pauses a mission, with *Continue*, *Restart* and *Quit*.

### Leaving

Quitting from the main menu calls the C runtime's `exit(0)`.

### The start's mouse click

`LECDirect3D.dll` presses and lets go of the left button where the pointer
is, by `mouse_event`, as it starts. The menus came up the same with and
without the click.

## In Reluva

| File | What's in it |
|---|---|
| `src/engines/starfighter/host/game_process.cpp` | The process: drive, stand-ins, loading, running |
| `src/engines/starfighter/host/registry.cpp` | The registry as the installer leaves it, and what the program adds to it kept |
| `src/engines/starfighter/host/player.cpp` | The process on a thread of its own: input to it, frames from it, pausing, stopping |
| `src/engines/starfighter/starfighter.cpp` | The window, the sound, the settings |
| `src/engines/starfighter/tools/host.cpp` | The `host` command: timed keys, pictures, sound to a file, speed |

- What the program keeps in the registry goes to `registry.txt` in the save
  folder, beside `Game/Save Games`. The installer's values are written afresh
  each time, with the size chosen in Reluva's settings.
- At most 60 frames a second are shown, as the game waited for the display.
- Losing focus stops the program's threads and its clock.
- The first controller is offered to the game, unless *Game Controller* is
  *Left Out*. One connected later isn't noticed *(inferred)*.
- The program sees a display of 1024 by 768, or larger if it's to draw
  larger, whatever the player's.
- The sizes it can draw at are the emulator's: 640 by 480, 800 by 600 and
  1024 by 768. With another it stops with a message.
- `GetOpenFileNameA` and `GetTabbedTextExtentA`, which it imports, aren't
  stood in for. No run has called them.

## Sources and checks

- **The registry:** the installer's script, and running the program with
  the values. The class and key numbers' meanings are *(inferred)* from
  their names and use.
- **Loading:** the files' headers and import tables.
- **Runs, December 2026**, by `reluva-tool starfighter host` at 640 by 480
  on a 4-processor machine with no graphics card, the pictures looked at by
  eye:
  - the loading screen, the LucasArts logo, the title and the menus;
  - a game named and saved, and in a second run found, with the date and
    time it was made, and loaded;
  - mission 1's briefing, opening scene and flight, its guns fired with
    Space, for 25 seconds, at 38 to 54 frames a second; the menus at 25 to 30;
  - left and right held from the same moment of flight, in two runs each by
    keyboard and controller (and by mouse in Reluva's window), turning the
    ship opposite ways; a controller's A button firing;
  - leaving by the main menu, with exit code 0;
  - sound given out in the logos, menus and flight. Nobody has listened to it.
- **From the launcher's program**, December 2026, on a made-up X display
  with real key presses and mouse movement and no sound device: a game made
  and saved, loaded by a second run, and mission 1 begun; steering and
  firing with the mouse; the pause menu; the program stopped while focus
  was away; leaving by the game's menu, and by closing the window.
- **Tests:** `starfighter.unit.host`, on a made-up program and libraries:
  the order and places they load in, the exit code, the registry.
  `starfighter.unit.player`: a program that ends, pauses, and is stopped
  busy, asleep and paused; and what's kept of the registry.
