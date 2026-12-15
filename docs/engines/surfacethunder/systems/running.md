# Battleship: Surface Thunder: running the game's own code

> **Status:** partial · **Code:** `src/engines/surfacethunder/host/game_process.{h,cpp}`, `src/engines/surfacethunder/tools/run.cpp` · **Checked against:** the English 1.0 release running in Reluva · **Confidence:** confirmed unless marked

## Overview

How the game is run: `Battleship2.exe` and the game's own `binkw32.dll`
run in Reluva's x86 interpreter, with Windows, DirectDraw and
DirectSound stood in for ([PLAN.md](../PLAN.md) says why). This page is
how the process is set up, what the program asks of it, and how far it
gets.

## How it works

### The process

`GameProcess` sets up what setup and the CD would leave on a player's
machine, from one folder an import made
([game-files.md](game-files.md)):

- **Drive C:** is the game folder, the program in its root (`C:\`).
  What the program writes there goes to the save folder, which it reads
  from first; without one it may write nothing.
- **Drive D:** is the same folder, a CD-ROM drive labelled `BATTLESHIP`.
  The program finds the CD by `%c:\Resource\Movies.Mgf`, which the import
  puts there.
- **The registry** holds what setup writes under
  `HKEY_LOCAL_MACHINE\SOFTWARE\Hasbro Interactive\BattleShip SURFACE THUNDER\Setup`:
  `Path` (`C:\`), `LanguageID` (`English`) and `Version` (`1.0`).
- **Threads:** the program's and Bink's each run on a thread of their
  own (`Win32Process::useHostThreads`).
- **Sound:** DirectSound. WINMM's wave output answers as a machine with
  no wave device does: Bink plays the movies' sound through DirectSound.
- `binkw32.dll` is loaded first, as the program imports from it, then
  the program.

### What the program does at start

Seen in the stand-ins' log (`-log`) of the 1.0 release:

1. DirectSound: `DirectSoundCreate`, imported by ordinal 1, and the
   card's caps.
2. DirectDraw through COM: `CoCreateInstance` of `CLSID_DirectDraw` for
   `IDirectDraw4`, then `Initialize`, `DirectDrawEnumerateExA` and the
   caps.
3. It asks the DirectDraw object for `IDirect3D3`. Reluva has no DirectX
   6 Direct3D yet, so it's refused, and the program chooses its own
   software renderer: it writes `DisplaySettings.ini` with
   `[Renderer] Type = 1`, `[VideoMode]` 640×480 at 16 bits, full
   screen. *(inferred)*: that 1 is the software renderer, from the
   pictures it then draws through DirectDraw alone; not yet traced in the
   code.
4. `CoCreateInstance` of DirectPlay's lobby (`IDirectPlayLobby3A`).
5. Its flipping chain, walked with `EnumAttachedSurfaces`, then the
   intro: Bink plays the Meyer/Glass logo and the opening movie from
   `MOVIES.MGF` while the program waits on the sound buffer's play
   position.

### How far it gets

With the shared stand-ins it needed added
([windows.md](../../../common/x86/windows.md),
[directx.md](../../../common/x86/directx.md),
[dsound.md](../../../common/x86/dsound.md)), the 1.0 release, in
`reluva-tool surfacethunder run`:

- plays the intro movies, which Escape skips;
- shows the main menu (Classic Battleship, Arcade Battleship, Options,
  Exit), which answers the mouse; Escape there quits, exit code 1;
- goes through Classic Battleship's menus (local or multiplayer, then
  the players, grid, type and rank) to the board, where the ships are
  placed, drawn by its software 3D renderer.

The intro and the menus run at about the game's speed. The board
doesn't: its frames take far longer in the interpreter, about 2 a
second on the machine the run was measured on, where the menus did
over 25.

Imported but never called so far: GDI32's `SetPixel`, `GetPixel` and
`SetDIBitsToDevice`, and USER32's `GetClassLongA`. A call to one ends
the run, naming it.

### The run command

`reluva-tool surfacethunder run <game folder>` runs it and reports how
far it gets: the imports nothing stands in for, by DLL, and on a
failure the last stand-ins called and where the program was.

- `-save <folder>`: the save folder.
- `-shots <folder>`, `-every <n>`: every nth frame shown, as a TGA.
- `-until <frame>`, `-limit <instructions>`: when to stop.
- `-click <frame>@<x>,<y>`, `-key <frame>@<name>[,<count>]`: input, at
  a frame.
- `-args "<arguments>"`: the program's arguments, as `-novideo`.
- `-log`: each stand-in called; `-files`: each file asked for;
  `-calls <n>`: how many of the last calls a failure lists;
  `-memory <MB>`: the process's memory.

## In Reluva

The engine itself doesn't run the game yet: `GameProcess` is driven
only by the run command. Playing it through Reluva's window, sound and
input is later work in [PLAN.md](../PLAN.md).

## Sources and checks

- Microsoft's DirectX 6 and Win32 documentation, for what each stand-in
  does.
- The program's imports, read from its PE header; what it calls, from
  the stand-ins' log.
- Runs of the English 1.0 release, imported from its CD, December 2026:
  the frames above were looked at.

## Open questions

- What the other renderer types in `DisplaySettings.ini` are, and how
  the program picks one when Direct3D is there.
- Why the board's frames are so slow: the renderer's own cost in the
  interpreter, or something the stand-ins do. It hasn't been profiled.
