# SimFarm: how its program is run

> **Status:** partial · **Code:** `src/engines/simfarm/simfarm.cpp` · **Checked against:** the program running in Reluva · **Confidence:** confirmed by running it, unless marked

## Overview

The game's `WSIMFARM.EXE` runs in Reluva's 16-bit x86 interpreter, on a
Windows 3.1 of Reluva's own ([win16.md](../../../common/x86/win16.md)), with
its input, picture and files from the
[shared host](../../../common/x86/win16-host.md).

## How it works

### Files

Read from the player's copy, but whatever the program opens for writing goes
in Reluva's folder for the game
([how](../../../common/x86/win16-host.md#what-reluva-supports)).

- **The archive and the crops it plays with** are opened for writing as the
  game starts, though they aren't meant to change: so they're copied, about
  490 KB.
- **`SCHEDUAL.HIS`** is written as the years go by, so it's copied too.
- **Saved games** are `*.SFM`, by the name typed, each 139,072 bytes, as
  the scenarios are. The game's windows for
  opening and saving list Reluva's folder and the game's as one.
- **`WSIMFARM.INI`** is made in `WINDOWS`, in Reluva's folder, as the CD's
  setup writes it ([settings](game-files.md#settings)), if it isn't there
  yet.

### Starting

- *Maxis Presents*, then the title at about 14 seconds, which waits for a
  click; then *Select a Region*.
- On the map of regions the eight outlined squares are the scenarios, and
  anywhere else is a new farm in that place's climate.
- A new farm starts with the *Map* open over the *Edit* window.
- With a saved farm's name on its command line, the program opens that farm
  after the title, without *Select a Region*. The name has to be of a file
  in its folder: it doesn't take a path from elsewhere.

### Time

The farm goes on by a timer asked for every millisecond (1:07ae), which
Windows gives [18.2 times a second](../../../common/x86/win16-windows.md#how-it-works).
Two more, at 1000 and 400 milliseconds, are for the windows (5:0469).

### Screen

- The screen is 640x480 with 256 colours, or larger by *Screen Size*. The
  windows are inside the main one (MDI).
- **The town's buildings** are drawn once the farm's time has started: a
  new farm paused at once has only their plots.
- **The airplane** is drawn on the window (5:0694), and its place then given
  up to be painted.
- **The Map keeps its last picture** until something has it drawn again. The
  ground's tiles are set again each week of the game, by the season and
  the soil's water (27:0348 to 27:0443), so a map left open shows other
  colours than one just opened.
- **Only a real move of the mouse is told as one.** A field just planted is
  drawn over several passes, and a move in between leaves part of it
  undrawn.
- **Its question boxes** draw their own buttons, with no letters for keys,
  so *Yes* and *No* have to be clicked.

### The damaged instruction

At 6:2785, in the drawing of the Map's *Groundwater* view, the 1.0c
program has `38 C0 00 F7 6E 06`. Everywhere else the compiler's code for a row
of the map is `B8 C0 00 F7 6E 06` (`mov ax, 192` and `imul` by the row): one
bit is wrong, in the byte at 0x15905 of the file.

It's so on the CD itself: the sector's error-detecting code agrees with the
wrong byte, and not with the right one (confirmed). So every copy has it.

A processor then reads the rest as other instructions, `OUTSB` among them,
which sends a byte to port 0. That does nothing, and the program goes on,
but it tests the wrong square for the standing water it should show.
Reluva's interpreter does the same.

### Sound

`MMSYSTEM.DLL` ([win16-multimedia.md](../../../common/x86/win16-multimedia.md)):
music from `SOUND/*.MID`, through MCI, and effects from `SOUND/*.WAV`.
[Three of the effects](game-files.md#three-sounds-it-cant-find) aren't
found, by the names the program has.

### Money

A farm that can't pay its taxes is warned, then has things auctioned until
the debt is paid, and goes on. In three farms left to themselves at *Ultra*,
to 2007 and beyond, that happened again and again, and no game came to an
end. A bank loan is paid each quarter; the program has messages for a farm
that can't, much the same: three months' warning, then an auction. The
funds never go below 0 (16:0036).

`CORN`, typed in the *Edit* window, gives the farm $10,000
([controls.md](controls.md#words)).

## In Reluva

`src/engines/simfarm/simfarm.cpp` makes the settings file, and gives
`x86::runWin16Program` (`src/emulation/x86/win16_host.h`) the program and the
sound; `reluva-tool simfarm play` runs it from a script.

## Sources and checks

- **Where the facts come from:** the program's own code, at the addresses
  given, the CD's image for its sector's code, and running it.
- The [game-files test](../TESTING.md#the-game-files-test).

## Open questions

- Whether a farm can be lost for good, and what's shown then. The printed
  manual says a bankrupt farm loses the game; the program's messages have
  none for that.
- How fast *Ultra* ran on a computer of the time.
