# Game++: running the original program

> **Status:** partial · **Code:** `src/engines/gamepp/host/`, `src/engines/gamepp/tools/host.cpp` · **Checked on:** US retail 1.0, an import, on Linux · **Confidence:** confirmed unless marked

## Overview

`focom.exe` runs in Reluva's [x86 emulator](../../../common/x86/README.md)
as far as the first tutorial mission, for the native engine to be checked
against ([PLAN.md](../PLAN.md)). It's a tool, `reluva-tool gamepp host`:
the launcher doesn't play the game this way.

## How it works

### What it's given

- **Its own libraries**, emulated beside it: `mss32.dll`, `Smush.dll`, and
  the C and C++ runtimes that came with it, `MSVCRT.DLL` and
  `MSVCP60.DLL`. The emulator's own runtimes lack some of what they ask of
  each other.
- **Two drives, both the game's folder.** C: is the install, in
  `C:\Resource\`, and what's written goes to a save folder. D: is a CD
  labelled `FOCOM_2`, which the disc check and the cut scenes need.
- **`Focom.ini`**, which setup writes and an import hasn't got: what the
  program does as it starts, a line each. It's written to the save folder
  with the paths above, and so are the empty folders `GameFiles`,
  `Players` and `Options`.
- **A DirectMusic device.** The check for DirectX 7 linked into the
  program asks for one. Without it, it takes the PC for one with DirectX 6
  and never looks for a Direct3D 7 device.
- **Input by window.** Its loading panel is a window of the first thread's,
  and the game's is made by another, so keys go to the one with the focus
  ([windows.md](../../../common/x86/windows.md)).

### The mouse

The game adds up the mouse's movements, which it reads from DirectInput,
and keeps the sum within a range of its own (0x679633). Where the pointer
is on the screen is its share of that range (0x6796e5). At 640 by 480, a
movement of 100 takes the pointer 80 pixels, as with a range of 800 by
600 *(inferred)*.

### How far it gets

| Part | State |
|---|---|
| Start, disc check, both archives | About 2 seconds |
| Opening movies and cut scenes | Played by its `Smush.dll`; Esc skips them |
| Menus | Drawn and used: a player made, chosen and saved (`Players\FoCom000.sfe`) |
| First tutorial mission, Desert Training (`T01M01`) | Loads and plays: the shuttle lands, two troopers join the three, and the tutorial goes from its first task for the player to its second |

The mission draws 30 frames a second on a PC without a graphics card, and
its camera's script updates 8 times a second.

### What it calls that isn't there

20 functions it imports have no stand-in, none of them called so far: the
console's, those that list a process's memory and modules, `Beep`,
`CreatePipe`, `SetLocalTime`, `SetParent` and `ShellExecuteA`. DirectPlay 4
isn't there either ([dplay.md](../../../common/x86/dplay.md) is version 3);
only multiplayer needs it *(inferred)*.

### The script commands told of

`-commands` writes each call a script's line makes to a file, with
`-operators` those inside expressions too:

```text
<seconds> <object> / <section> <line> <library>: <command> (<arguments, in hexadecimal>)
```

The names are the program's own. It registers each library's functions
and, for the editor it was built with, their names, through entries of a
few classes' tables of functions. Reluva puts a few instructions of its
own before those, and before each function registered, so that a call is
told of however it's made. The addresses are 1.0's, and it refuses any
other program.

| What it's told | Class | Entry |
|---|---|---|
| An operator's function | `GamePPSysLibraryOp` | 0x7d49b0 |
| An operator's name | `GamePPVisLibraryOp` | 0x7d5220 |
| A command's function | `GamePPGlobalSysArgumentSubFunc` | 0x7cf3e0 |
| A command's name, a group's | `GamePPGlobalVisArgumentSubFunc` | 0x7cf460, 0x7cf46c |
| Whose those lists are | `GamePPSysLibraryProc`, `GamePPVisLibraryProc` | 0x7c4c30, 0x7c506c |
| A library's name | `GamePPSysLibraryDefer`'s constructor | 0x517af0 |

## In Reluva

- `host/game_process.cpp`: the program and its libraries loaded, and what
  they're given.
- `host/script_commands.cpp`: its script commands, named, and each call.
- `src/engines/gamepp/tools/host.cpp`: the command, which plays by a script (`-do`) or by
  what's added to a file as it runs (`-follow`), and saves pictures.

What the commands are is in [scripts.md](scripts.md).

## Sources and checks

- **Where the facts come from:** the program run, and its code at the
  addresses given.
- **How it was checked:** played through the menus into the mission twice,
  each from an empty save folder, by pictures of its screen. Of the 9,620
  different calls logged in the second, 8,594 are word for word in the
  script files ([code-bin.md](../formats/code-bin.md)). The game-files
  test compares the commands registered and the first calls.
- **Not checked:** the sound, which wasn't listened to, and the picture
  against the original on a PC.

## Open questions

- What sets the mouse's range: perhaps the scripts' own 2D stage, which
  they call virtual.
- A few blue points and lines at the picture's left and top edges, in the
  mission: the game's, or the emulator's drawing.
- Everything after the tutorial's second task.
