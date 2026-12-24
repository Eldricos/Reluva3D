# Star Trek: Starfleet Academy: running the game's own program

> **Status:** partial · **Code:** `src/engines/stacademy/host/`, `src/engines/stacademy/stacademy.cpp`, `src/engines/stacademy/tools/run.cpp` · **Checked against:** runs of `sfa.exe` and `sfad3d.exe` (1.00) in the x86 emulator, and their code · **Confidence:** confirmed unless marked

## Overview

The game is its own program, run in Reluva's
[x86 emulator](../../../common/x86/README.md) with Windows stood in for.
There are two of it: `sfa.exe` draws its 3D itself, `sfad3d.exe` with
Direct3D. What follows is `sfa.exe`'s unless it says otherwise.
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

A [saved game](../formats/saves.md) holds the scripts' variables. `currentNode` says where in the story the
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
mission runs at whatever rate the computer can draw, and goes on by the time
passed, at least 10 ms a step (`0x43e52e`); films are held to their own 15 a
second.

`sfad3d.exe` runs in 16-bit colour. Its films and menus reach the screen as
above. A mission's frame is drawn in the back buffer and shown by a flip:
the 2D that changed is copied in by a Lock; the 16 by 16 pieces of the
picture that changed are cleared, colour and depth, a call for each run of
them; more is written by another Lock; then everything in 3D is drawn by one
execute buffer of transformed, lit vertices, and the pointer last. The stars
aren't in the buffer, so they are inferred to be what the second Lock writes.
Textures are 565, chosen from those offered (`errlog.txt`, which only this
program writes, lists them).

### Input

- **The mouse** is read through DirectInput, as movement and as the
  buttons' state once a frame (`0x542cb4`). The program draws its own
  pointer, and moves it a pixel for each the mouse moves.
- **Joysticks** are looked for through `joyGetDevCaps` and `joyGetPosEx`,
  the first two, as the program starts (`0x42deb0`) and not again. One is used
  only once *Use Joystick* is on in the Settings, which then has it
  calibrated: the program waits for its buttons without looking for messages.

The commands its keys give are in [controls.md](controls.md).

### Network

Games over IPX are in [network.md](network.md). A modem or a direct
connection says *No valid transport device detected*.

### A mission's end

Seen for the first mission. Its seven objectives are done once the ship is
back at the starbase, but it goes on until the starbase is hailed (`h`, then
its number) and *Mission accomplished, Starfleet.* is chosen. The debriefing
film (`GRSIN001`) follows, then the Save Game menu, whose *Continue* starts
the next film (`G02WE003`, on CD 2). If the ship is destroyed, `GRSIN011` and
`GRSIN002` play and the same menu comes up.

## In Reluva

### Running it

The setting *3D Drawing* chooses the program: `sfa.exe` unless it's
`direct3d`, which is `sfad3d.exe`. A game saved by the first loads in the
second.

`GameProcess` sets the program up: the game's folder is drive C:, what
it writes goes to the player's save folder and is read back from there
first, and drive D: is one of `cd1` to `cd5`, with its label. It writes
`sfa.cfg` and makes `savegame` if they aren't there. WSOCK32's functions are
Reluva's own ([network.md](network.md)).

`Player` runs it on a thread of its own, in real time, and the engine's
thread shows its frames and passes on the input. The parts of a frame are
gathered (`DirectX::gatherChanges`) and shown as one when the program next looks
for messages, at most 60 a second, or the launcher's frame limit, between 30
and 100. Shown one by one they tore the picture, and
cost most of the time.

Input is given at the same point, or after 100 ms without one, for the
joystick's calibration. A button's changes are kept 70 ms apart, so that
the program sees a quick click.

Controllers are always offered as its joysticks; it needs one connected
as it starts.

The launcher's pause holds the program's threads and its clock.

### Continuing a saved game

The launcher's **Continue Game** gives the slot. `Player` skips the opening
films with Escape. As the program is about to show its main menu
(`0x4456a0`), Reluva calls in its place what that menu's Load would: the
script's own procedure, with the slot (through `0x442270`). The game goes to
its Save Game page with the save loaded, as it does from its menu, and
*Continue* there goes on with the story. The main menu is shown as usual
after that.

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
lists the commands. `-program sfad3d.exe` plays the Direct3D program, and
`-messages` writes what the program's scripts say of themselves
([missions.md](missions.md#messages-for-its-makers)).

## Sources and checks

- `sfa.exe`'s disassembly at the addresses given, and `sfad3d.exe`'s for
  the CD request.
- Scripted runs with the files opened and the functions called written out.
- `sfad3d.exe` beside `sfa.exe`: the same script given to both, to the first
  mission's minefield. The starbase, ships, sun, nebula, phasers, text and
  radar were as each other's, at slightly different moments as the two load
  at different speeds. Twenty seconds of a mission took 6 seconds to run with
  `sfa.exe` and 10 with `sfad3d.exe`, on four processors.
- The CD change: a saved game altered as above, with all five CDs and
  with CD 5 left out, when the program's own *Insert CD 5* came up.
- The frame rate: turning for the same time came to 59.2°, 61.6° and 61.8° at
  30, 60 and 100 frames a second, and speeding up to 522, 507 and 520.
- **Continue Game** with either program: the same page as by the game's own
  menu, with the save loaded.
- The first mission's end: scripted runs in which the mines and their
  controllers were put in front of the ship by writing their positions in the
  program's memory, then fired on and towed with the game's own keys. It shows
  the objectives, films and menus work, not that the mission can be won as a
  player would.
- Two earlier runs of that kind stopped, one saying *Total went
  negative!!!*, one with a fault at `0x445a18`. That address is in the
  function that gives memory back, and the pointer it was given was the
  number 2000.0, the distance the script was writing: it had written over
  memory put to another use. The first stop wasn't traced, but the total is
  the same function's, less the size kept before each block, so the same
  cause is likely. Two fights of over 310 s with the memory left alone had
  neither.

## Open questions

- Whether everything in a mission goes by time, not frames
  ([UNCONFIRMED.md](../UNCONFIRMED.md)).
- Whether each mission can be won: all were tried by script
  ([missions.md](missions.md#sources-and-checks)), none by a person.
