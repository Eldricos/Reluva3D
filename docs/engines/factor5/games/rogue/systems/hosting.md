# Rogue Squadron 3D: running the retail program

> **Status:** partial · **Code:** `src/engines/factor5/host/`, `src/engines/factor5/tools/host.cpp` · **Checked against:** the retail `Rogue Squadron.EXE`, version 1.3, run in Reluva's x86 emulator, and its code · **Confidence:** seen, not traced unless marked

## Overview

The plan's way B ([PLAN.md](../PLAN.md#two-ways-to-play-the-game)):
`Rogue Squadron.EXE` run as it shipped in Reluva's x86 emulator
([docs/common/x86/](../../../../../common/x86/README.md)), drawing through
Direct3D. The launcher the game comes with, `ROGUE.EXE`, isn't run.

## How it works

### Its machine

- **Drive C** is the install, the game being in `C:\`. What it writes
  goes to a save folder: the pilots' files and the high scores, in
  `PlayerProfiles`. The game doesn't make that folder or its `Backup`, so
  Reluva does.
- **Drive D** is a CD-ROM drive labelled `ROGUE_1_000`, as the CD is, with
  the CD's two bundles in `ROGUE\DATA`. That's all the game's check of its
  CD looks at ([first-survey.md](../research/first-survey.md#the-cd-check)).
  The folder they're in has to be named `ROGUE`: a copy of the CD's
  `ROGUE` folder under another name can't be used yet.
- **The registry** has what the installer writes: the CD's drive, the
  game's folder and that there's sound. No display device is named, so
  the game says so in its log, and takes the first, the primary display.
- **The processor** is a 1 GHz one by the clock: the game times each
  frame by the time-stamp counter over the speed it measured (`0x56a010`).

### What it asks Windows for

DirectDraw, DirectInput, DirectSound (its functions 1 and 2, by number),
WINMM's timers, `IFORCE2.DLL`, and the usual KERNEL32, USER32, GDI32,
ADVAPI32 and ole32 *(confirmed)*, by its import table. Nothing it imports
is missing. What no game before it had needed:

| Call | Where | What Reluva answers |
|---|---|---|
| `SearchPathA` | `0x57686e` | Looks for `glide2x.dll`: not found, so there's no Glide |
| `DirectSoundEnumerateA`, by its number, 2 | `0x5bb090` | The one card |
| `SetConsoleMode`, `ReadConsoleInputA` | `0x5a43e2`, `0x5a43f8` | There's no console. The C runtime's, for a key typed in one; not seen called |
| `GetWindowWord`, `SetWindowWord`, `DefMDIChildProcA`, `SetScrollPos`, `SetScrollInfo`, `ShowScrollBar` | `0x589e90` to `0x58a4a3` | As for any window. They're for windows of text for the game's makers *(from the code)*; not seen called |
| `IFORCE2.DLL`'s `_IFLoadProjectFile@8`, `_IFCreateEffects@12`, `_IFReleaseEffects@8`, `_IFReleaseProject@4` | The force feedback of `BUNDLE.003` | 0: no effects |

### Its log

The program still writes a log for its makers: the machine it finds, its
memory, the pilots loaded and saved. One function writes every line
(`0x587a50`), to a window and a file if they're turned on (`0x796651`,
`0x796652`) *(from the code)*; neither was. Reluva can put its own in that
function's place and show the lines.

## In Reluva

- **`GameProcess`** (`src/engines/factor5/host/game_process.cpp`): the
  process, its drives, registry and devices.
- **`reluva-tool factor5 host`** runs it for some seconds without a
  window, with keys, clicks and a controller's stick at set times. It
  keeps pictures (`-frames`), the sound (`-wav`), the log (`-log`) and the
  files opened (`-files`). `-pad` connects a controller. Run by itself it
  lists the rest.

Two runs that show what works, the first making pilots and the second
flying as one of them:

```bash
reluva-tool factor5 host <install> -seconds 40 -write <saves> -frames 1 <pictures> \
    -keys "6:esc,9:esc,14:enter,19:enter,24:enter,29:enter"
```

```bash
reluva-tool factor5 host <install> -seconds 75 -write <saves> -frames 1 <pictures> \
    -keys "6:esc,9:esc,14:enter,19:enter,24:enter,29:enter,34:enter,39:enter,44:enter,48:ctrl/1,48.4:m,53:right/2,56:left/2,60:ctrl/8"
```

Run so on an import: the opening, the front end, a pilot made, saved and
loaded by the next run, and *Ambush at Mos Eisley* flown for four minutes,
steered by the arrow keys and firing. Flight is drawn at 30 to 78 frames a
second, on a 4-core Linux machine with no graphics card, and the front end
at up to 290.

## Sources and checks

- **Where the facts come from:** the program's import table, its code at
  the addresses given, and what the runs opened, logged and drew.
- `factor5.unit.host` checks the drives, the save folder, the libraries'
  answers, and what's said when the game can't be started. It has none of
  the game's code to run.
- **Confidence:** seen, not traced unless marked. Nobody has played it, or
  listened to it.

## Open questions

- **The controls:** a controller that doesn't steer, a hard bank to the
  left with mouse control on, and the pointer in the menus
  ([UNCONFIRMED.md](../UNCONFIRMED.md#seen-running-not-traced-in-the-code)).
- **The opening's sound is louder than it can be kept.** In places it goes
  past 16 bits and is cut off, in one sample of a hundred at the most over
  5 seconds. Whether the original's does too isn't known.
- **What it looks for and doesn't find:** `language.tab`, `lngm.dat` and
  `swe.set` in its folder. No install seen has them; another language's
  may *(guessed)*.
