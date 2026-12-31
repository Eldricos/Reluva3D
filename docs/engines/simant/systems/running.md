# SimAnt: how its program is run

> **Status:** done · **Code:** `src/engines/simant/simant.cpp` · **Checked against:** the program running in Reluva · **Confidence:** confirmed by running it, unless marked

## Overview

The game's `SIMANTW.EXE` runs in Reluva's 16-bit x86 interpreter, on a
Windows 3.1 of Reluva's own ([win16.md](../../../common/x86/win16.md)), with
its input, picture and files from the
[shared host](../../../common/x86/win16-host.md).

## How it works

### Files

Read from the player's copy, but whatever the program opens for writing
goes in Reluva's folder for the game
([how](../../../common/x86/win16-host.md#what-reluva-supports)).

- **`SHARED`, `SOUND` and `WINGANT`** (`.DAT` and `.NDX`) are opened for
  writing as the game starts, though they aren't seen to change: so they're
  copied, about 900 KB.
- **Saved games** are `*.ANT`, by the name typed. The game's dialogs list
  Reluva's folder and the game's as one.
- **`LANGUAGE.DAT`, `FONT5` and `FONT6`** are looked for; the English
  release has none, and does without.
- A save's name on the command line is ignored, so *Continue Game* isn't
  offered.

### Screen and time

- The screen has 256 colours. The program places its windows for 640x480,
  and on a larger desktop leaves the rest to the player.
- The arrow keys move the pointer by 8 pixels (1:0e8c), so it's drawn in
  the picture until the mouse is next moved.
- The clock is milliseconds, and the timers are
  [the PC's](../../../common/x86/win16-windows.md#how-it-works). The program asks for messages
  without waiting, over and over.

### Sound

`MMSYSTEM.DLL` ([win16-multimedia.md](../../../common/x86/win16-multimedia.md)):
music from `SOUND/*.MID`, through MCI, and effects from `SOUND.DAT` as
waves. The music plays on [FM](../../../common/audio/fm.md), or on
[the player's own instruments](../../../common/audio/soundfont.md). Without a
sound output, it's told of no such library and runs
silently.

When an effect cuts another short, the program frees the first's header
before it hears that it has ended, and then reads it (2:8154). It works
because the next header has taken its place:
[cpu16.md](../../../common/x86/cpu16.md).

## In Reluva

`src/engines/simant/simant.cpp` gives `x86::runWin16Program`
(`src/emulation/x86/win16_host.h`) the program, its controls, the screen's
size and the sound; `reluva-tool simant play` runs it from a script.

## Sources and checks

- **Where the facts come from:** the program's own code, at the addresses
  given, and watching what it opens.
- The [game-files test](../TESTING.md#the-game-files-test).

## Open questions

- How fast Ultra ran on a computer of the time:
  [UNCONFIRMED.md](../UNCONFIRMED.md).
