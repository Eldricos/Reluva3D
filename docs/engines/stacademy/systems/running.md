# Star Trek: Starfleet Academy: running the game's own program

> **Status:** partial · **Code:** `src/engines/stacademy/host/`, `src/engines/stacademy/stacademy.cpp`, `src/engines/stacademy/tools/run.cpp` · **Checked against:** runs of `sfa.exe` (1.00) in the x86 emulator, and its code · **Confidence:** confirmed unless marked

## Overview

The game is its own program, `sfa.exe`, run in Reluva's
[x86 emulator](../../../common/x86/README.md) with Windows stood in for.
This page says what the program expects of the computer, and what Reluva
gives it.

## How it works

### Drives, settings and saves

Films and voices are read from the folders `sfa.cfg` names (`moviePath=`,
`voicePath=`), which the installer sets to the CD's drive. The program
copies each mission's voices from the CD into `data\` as the mission loads.

It writes, all in its own folder:

| File | What |
|---|---|
| `options.cfg` | The Settings menu's, the joystick's calibration among them |
| `custom.kbf` | Keys changed on the Keyboard page |
| `savegame\saveg<nn>.sav` | The saved games; `99` is made as a new game starts |
| `savegame\savegame.sav` | The list of them |
| `data\M<nn>*.ACM` | The mission's voices |

It doesn't make `savegame\` itself: the installer does.

A saved game holds the scripts' variables, each with its value, its name
and the script it belongs to. `currentNode` says where in the story the
player is: set to 6, 12 or 25 in a copy, the game went on from a film on
CD 2, 3 or 5.

### The CD it needs

When a film or voice is on another CD, one function puts up *Insert CD*
with its number and waits (`0x43d980` in `sfa.exe`, `0x43e4f0` in
`sfad3d.exe`, starting with the same 17 bytes). It takes the number in
ECX, and returns 1 once that CD is in the drive. Left with Escape, the
game goes back to its menu.

### Frames

The screen is 640 by 480 in 256 colours, through DirectDraw. The program
draws a frame in memory, then puts it on the screen in up to 40 parts, a
Lock and Unlock of the primary surface each (`0x5521d0`). After a frame
it looks for Windows messages. Nothing in it waits for the display, so a
mission runs at whatever rate the computer can draw; films are held to
their own 15 a second.

### Input

- **The mouse** is read through DirectInput, as movement and as the
  buttons' state once a frame (`0x542cb4`). The program draws its own
  pointer, and moves it a pixel for each the mouse moves.
- **Joysticks** are looked for through `joyGetDevCaps` and `joyGetPosEx`,
  the first two, as the program starts (`0x42deb0`) and not again. One is used
  only once *Use Joystick* is on in the Settings, which then has it
  calibrated: the program waits for its buttons without looking for messages.

### Network

It imports WSOCK32 by ordinal for IPX, and says *Unknown error* when that
can't start, *No valid transport device detected* for a modem or a
direct connection. The rest of the game doesn't need it.

## In Reluva

### Running it

`GameProcess` sets the program up: the game's folder is drive C:, what
it writes goes to the player's save folder and is read back from there
first, and drive D: is one of `cd1` to `cd5`, with its label. It writes
`sfa.cfg` and makes `savegame` if they aren't there. WSOCK32's functions
all fail.

`Player` runs it on a thread of its own, in real time, and the engine's
thread shows its frames and passes on the input. The parts of a frame are
gathered (`DirectX::gatherChanges`) and shown as one when the program next looks
for messages, at most 60 a second. Shown one by one they tore the picture, and
cost most of the time.

Input is given at the same point, or after 100 ms without one, for the
joystick's calibration. A button's changes are kept 70 ms apart, so that
the program sees a quick click.

Controllers are always offered as its joysticks; it needs one connected
as it starts.

The launcher's pause holds the program's threads and its clock.

### Changing the CD

Reluva finds the function that asks by its first bytes and puts its own
code before it. If the import has that CD, it goes in the drive and the
function returns 1 at once; if not, the program asks as it always did. A
program without that function isn't started, as it would stop at its
first CD change.

### Scripted runs

```sh
reluva-tool stacademy run <game folder> <script> -save <folder> -shots <folder>
```

plays a script of clicks, keys and pictures to take, with no window. Its
clock goes by the instructions run (100,000 a millisecond unless `-speed` says
otherwise), so a script does the same on any computer: three runs of
`tests/engines/stacademy/data/new-game.txt`'s steps gave the same files at
the same times and the same pictures. `reluva-tool help stacademy run`
lists the commands.

## Sources and checks

- `sfa.exe`'s disassembly at the addresses given, and `sfad3d.exe`'s for
  the CD request.
- Scripted runs with the files opened and the functions called written out.
- The CD change: a saved game altered as above, with all five CDs and
  with CD 5 left out, when the program's own *Insert CD 5* came up.
- The frame rate: a turn and an acceleration of the same length at 60,000
  and 300,000 instructions a millisecond, about 40 and 60 frames a
  second, came out nearly the same.

## Open questions

- Whether everything in a mission goes by time, not frames
  ([UNCONFIRMED.md](../UNCONFIRMED.md)).
- How a mission ends: no run has got there.
