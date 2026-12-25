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

The program reads the keyboard, the mouse and one controller through
DirectInput 8: [controls.md](controls.md). Esc pauses a mission, with
*Continue*, *Restart* and *Quit*; the menu takes a key once it has opened,
about a second later.

### Leaving

### Drawing

- The Direct3D renderer draws at the size in the registry to a 32-bit
  target with a 32-bit depth buffer (`D3DFMT_D32`), and needs nothing the
  emulator's GPU drawing can't do, in the menus and in the missions seen.
- It makes one pixel shader, for the menus: the texture times the vertex's
  colour, plus a constant, which is Flash's change of colour. The GPU draws
  it as two texture stages
  ([directx.md](../../../common/x86/directx.md#drawing-on-the-gpu)).
- **The menus go at 28.6 frames a second at best.** Their player moves on in
  steps of 35 milliseconds (`Europa.exe`, 0x4299b4, 0x4299c3), one picture a step,
  the same on the processor and the GPU. They have a size of their own
  ([graphics.md](graphics.md#sizes)).
- The main loop of a mission (`CTaskManager::Execute`, `LECCore.dll`,
  0x1002327a) has no such wait: a frame starts as the last one ends, and the
  world moves on by the time it took ([graphics.md](graphics.md#time)).

### Going straight to a mission

`Game/User.con` in the game's folder holds the player's own console
commands, run as the game starts. With these, L pressed in flight goes to
mission `n08`; the menus take the key for themselves:

```text
DefProc GoN8
   movetostep n08
EndProc
BindKey KEY_L, KeyDown, GoN8
```

The names tried are `r03`, `n08` and `r23`. `movetostep` bound to the key
itself, without the `DefProc`, ended the program with a script error.

Quitting from the main menu calls the C runtime's `exit(0)`.

### The start's mouse click

`LECDirect3D.dll` presses and lets go of the left button where the pointer
is, by `mouse_event`, as it starts. The menus came up the same with and
without the click.

## In Reluva

| File | What's in it |
|---|---|
| `src/engines/starfighter/host/game_process.cpp` | The process: drive, stand-ins, loading, running |
| `src/engines/starfighter/host/picture.cpp` | The picture's size, shape and smoothing ([graphics.md](graphics.md)) |
| `src/engines/starfighter/host/registry.cpp` | The registry as the installer leaves it, and what the program adds to it kept |
| `src/engines/starfighter/host/player.cpp` | The process on a thread of its own: input to it, frames from it, pausing, stopping |
| `src/engines/starfighter/starfighter.cpp` | The window, the sound, the settings |
| `src/engines/starfighter/tools/host.cpp` | The `host` command: timed keys, pictures, sound to a file, speed |
| `src/engines/starfighter/tools/play.cpp` | The `play` command: into mission 1 and paused, as from the launcher, with what happens checked |

- What the program keeps in the registry goes to `registry.txt` in the save
  folder, beside `Game/Save Games`. The installer's values are written afresh
  each time, with the size chosen in Reluva's settings.
- The 3D is drawn on the GPU unless *3D Drawn By* is *The Processor*, or
  there's no GPU. `reluva-tool starfighter host` draws on the processor
  unless given `-gpu`.
- At most 60 frames a second are shown, as the game waited for the display.
- Losing focus, or Pause/Break where it's turned on, stops the program's
  threads and its clock.
- The first controller is given to the game, unless *Game Controller* is
  *Left Out* ([controls.md](controls.md#in-reluva)).
- The program sees a display of 1024 by 768, or larger if it's to draw
  larger, whatever the player's.
- The size and shape it draws at, and smoothing: [graphics.md](graphics.md#in-reluva).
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
- **The GPU's drawing, December 2026**, on a machine without a graphics card,
  by Mesa's software Vulkan:
  - the menus, at 640 by 480, at 28.6 frames a second for most, down to 15 to
    18 on the main menu, and the final mission at 1024 by 768 at 8 to 13; the processor's
    drawing, at 13 to 17 in flight, is faster there. The part of a frame a
    graphics card wouldn't take over, readying the triangles and sending
    them, took 2 to 9 milliseconds;
  - one draw in 300 of the menus and missions `r01`, `n08` and `r23` drawn
    both ways and compared
    ([directx.md](../../../common/x86/directx.md#drawing-on-the-gpu));
  - on a graphics card: not run yet.
- **From the launcher's program**, December 2026, on a made-up X display
  with real key presses and mouse movement and no sound device: a game made
  and saved, loaded by a second run, and mission 1 begun; steering and
  firing with the mouse; the pause menu; the program stopped while focus
  was away; leaving by the game's menu, and by closing the window. The
  program stopped in a mission by Pause/Break, going on by it, and left
  while stopped.
- **Tests:** `starfighter.unit.host`, on a made-up program and libraries:
  the order and places they load in, the exit code, the registry.
  `starfighter.unit.player`: a program that ends, pauses, and is stopped
  busy, asleep and paused; and what's kept of the registry.
