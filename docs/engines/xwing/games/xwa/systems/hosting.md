# X-Wing Alliance: running the retail program

> **Status:** partial · **Code:** `src/engines/xwing/host/`, `src/engines/xwing/tools/host.cpp` · **Checked against:** the retail `XWINGALLIANCE.EXE` run in Reluva's x86 emulator, and its code · **Confidence:** seen, not traced unless marked

## Overview

The plan's way B ([PLAN.md](../PLAN.md#two-ways-to-play-the-game)):
`XWINGALLIANCE.EXE` run as it shipped in Reluva's x86 emulator
([docs/common/x86/](../../../../../common/x86/README.md)), with
`TGSMUSH.DLL` from the install playing its movies.

## How it works

### Its machine

The install is drive C, what the game writes going to a save folder:
`config.cfg`, its settings, and a pilot's `.plt`. A CD's files are drive
D, under the CD's volume label. `skipintro` on the command line leaves
out the opening movies.

### What it asks Windows for

It imports DirectDraw, DirectInput, DirectSound and DirectPlay (each by
its first export's number but DirectDraw), WINMM, `TGSMUSH.DLL` and the
usual KERNEL32, USER32, GDI32, SHELL32, ADVAPI32 and ole32
*(confirmed)*. What it needed that no game before it had:

| Call | Where | What Reluva answers |
|---|---|---|
| `GlobalReAlloc` | `0x4c9e6c` | A larger block |
| `_hread` on a drive's file | `0x4c9c08` | The file's bytes; without them flight has no pictures |
| `GetVerticalBlankStatus` | `0x506ab6` | A 60 Hz display by the clock: each frame of flight waits for a blank to begin *(from the code)* |
| `ShowWindowAsync` | `0x53fc37` | Shows the window: a second copy brings the first forward *(inferred)* |
| `CreateDCA`, `SetTextCharacterExtra` | `0x53fc85`, `0x53fd11` | The screen's, for a message drawn straight on it |
| `DirectPlayCreate` | `0x532c7b` | Fails: the game wants `IDirectPlay4`, which the emulator hasn't yet |
| `ShellExecuteA` | `0x503e8c` | Fails: no web browser is opened |

Nothing stands in for `mciSendCommandA`, `auxGetNumDevs`,
`auxGetDevCapsA` and `auxSetVolume` (WINMM, the CD's own audio): no run
has called them.

### Its CDs

Each time it needs a CD it calls one check (`0x52c730`), its argument 0
for CD 1 or anything else for CD 2. The check opens `DISK1.ID`, at the
CD's root or in `ALLIANCE`, or `DISK2.ID`, then
`WAVE/REBEL_PILOT1/A0P1001.WAV`, and answers whether both were there
*(from the code)*. Reluva jumps from its start to code of its own that
puts that CD in the drive, so the game never asks a player to change it.

### Drawing

A new pilot flies with the game's software renderer, at 640 by 480 in
16-bit colour. Direct3D 1, with execute buffers, is a choice in its
options (`use_3d_hardware1` in `config.cfg`).

Through the emulator's Direct3D it flies too, but with its texture
detail at the highest (`textureres1 2`), large surfaces are white; at the
lowest they aren't. Why isn't known
([UNCONFIRMED.md](../UNCONFIRMED.md)).

## In Reluva

- **`GameProcess`** (`src/engines/xwing/host/game_process.cpp`): the
  process, its drives and its devices.
- **`Player`** (`src/engines/xwing/host/player.cpp`): the process on a
  thread of its own, taking the window's input at each frame and as it
  waits for messages, and giving its frames, 60 a second at most, and its
  sound. Paused (Pause/Break, or the window left), the program and its
  clock stop. Left, its window is closed, and it ends by itself; in
  flight it doesn't, and is stopped.
- **`XwingEngine`** (`src/engines/xwing/xwing.cpp`): the window. How the
  game is flown: [controls.md](controls.md).
- **`reluva-tool xwing play`** plays by that engine for some seconds,
  from a script of keys, clicks and mouse movement, keeping pictures and
  sound; `-pause` pauses it.
- **`reluva-tool xwing host`** runs it for some seconds with keys and
  clicks at set times, keeping pictures (`-frames`), the sound (`-wav`)
  and the files it opened (`-files`). `-pad` connects a controller at
  rest: the game asks for a joystick before it lets a pilot fly.

Played so, and in Reluva's window: the opening movies, a pilot made and
found again the next time, the first mission launched and flown by mouse
and by arrow keys, a skirmish, a pause of five seconds, and the game's
menu in flight. Run by `host` on an import of both CDs, the front end works, and the campaign's
first mission and a skirmish are flown at 25 to 31 frames a second by the
software renderer, on a 4-core Linux machine. The mission was started with
CD 2 in the drive: the check asked for CD 1, and found it.

What Direct3D draws was seen in the trial before this code, not yet by the
command, which has no choice of renderer.

## Sources and checks

- **Where the facts come from:** `XWINGALLIANCE.EXE`'s imports, its code
  at the addresses given, and what it did when run.
- **How it was checked:** by the pictures and sound of runs, by eye and
  by measure, with no recording of the original to compare with.

## Open questions

- Why Direct3D's large surfaces are white at the highest texture detail.
- When it asks for CD 2: only the drive's change to it was checked, not a
  battle that needs it.
- Whether its timing is the original's: nothing was compared with it.
