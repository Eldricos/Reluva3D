# TerraGlyph: running the game's own program

> **Status:** partial · **Code:** `src/engines/terraglyph/host/game_process.cpp`, `src/engines/terraglyph/tools/run.cpp` · **Checked against:** the English GSP CD's program, running in Reluva's x86 interpreter · **Confidence:** confirmed unless marked

## Overview

Phantom of the Knight is run as its own program, `Scooby.exe`, in
Reluva's x86 interpreter, with Bink's library, `binkw32.dll`, loaded
beside it, and Windows, DirectX and WinMM stood in for
([PLAN.md](../PLAN.md#decisions)). This page says how the two are
loaded, what drives they see, and how far the program gets.

## How it works

### What the program calls

The program imports 205 functions:

- DirectDraw (`DirectDrawCreate`), DirectSound, and DirectInput
  (`DirectInputCreateEx`);
- WinMM, IMM32, WINSPOOL, SHELL32, ADVAPI32, GDI32, USER32 and KERNEL32;
- 11 from Bink's library.

Bink's library imports 100, its sound going through WinMM's `waveOut`.
Each is now stood in for
([windows.md](../../../common/x86/windows.md),
[wave-out.md](../../../common/x86/wave-out.md)). The printing functions
are there only for the program to find no printer.

### How far it gets

In order (the frames with no input):

1. It reads its settings, checks that it's the only copy running
   (a semaphore, then `FindWindowA`), and makes its window. It then
   takes the screen with DirectDraw, sets up DirectSound and its four
   streams, and DirectInput's keyboard and mouse.
2. It opens the art file, `TGIFILE.ART`, after trying `C:\TGIFILE.ART`
   and `D:\Scooby\TGIFILE0.ART`. It then opens `sfx.dat`, `voice.dat`
   and `music.dat`, each tried on C: first.
3. It plays three films:
   - `BK.026`, The Learning Company's logo, from frame 13;
   - `BK.027`, TerraGlyph's logo, from frame 419, after it reads
     `object.ini`;
   - `BK.028`, the title, "Scooby-Doo! Phantom of the Knight", from
     frame 468.
4. It shows the Guest Book, where a player signs in: the book, the
   alphabet and digits to spell a name with, *Sign In*, *Quit* and
   *Play*. With Escape pressed at frame 700, it's there by frame 721.
   A run with Escape at frames 40, 400 and 700 was still there at frame
   1,303: 12 billion instructions, 53 seconds on the machine it was
   tried on.

- **Skipping:** Escape skips the title film, straight to the Guest Book.
  Neither logo film skips, by Escape, Space or a click, and a click
  doesn't skip the title either *(seen, not traced)*.
- **Input:** the films' loop polls `GetAsyncKeyState` for the four
  arrow keys (0x43f840, from the table at 0x4702c4), and DirectInput's
  keyboard and mouse.

## In Reluva

### Loading and starting

- `binkw32.dll` is loaded first at its own address (0x20000), then
  `Scooby.exe` at 0x400000. The library's start-up runs, then the
  program from its entry point.
- The program believes it's in `C:\`: drive C: is the game's folder,
  where the program and `object.ini` are. What it writes goes to a save
  folder, if one is given; otherwise writing isn't allowed.
- The import's `cd/` folder is drive D:. The drive is a CD (type 5),
  the only kind the program looks for its CD on (0x43ff7d). It finds
  `D:\Phantom.CD` there, and so reads `D:\Scooby\`
  ([game-files.md](game-files.md#finding-the-cd)).
- The program's threads each run on a host thread of their own
  (`Win32Process::useHostThreads`):
  - it makes four sound streams, each on a thread made suspended and
    then resumed (0x445fed), whose names come from its "SoundStream"
    settings;
  - Bink's library makes a thread for a film's sound.
- The screen is 640 by 480.

### Running it by hand

`reluva-tool terraglyph run <game folder>` runs the program headless,
on an import's folder. It says:

- what nothing stands in for;
- with `-log`, each stand-in called;
- with `-files`, each file opened, and at which frame;
- where a failure was, and the last stand-ins called.

Other options:

- `-shots <folder>` writes frames as TGA files, every 25th, or every
  `-every`'s;
- `-until <frame>` stops at a frame;
- `-key <frame>@<key>` and `-click <frame>@<x>,<y>` press a key or click
  at a frame, let go at the next;
- `-save <folder>` is where the program's writes go;
- `-limit` caps the instructions run.

## Sources and checks

- **Where the facts come from:** the two files' import tables, and the
  program running in the interpreter; the addresses, from `Scooby.exe`'s
  code.
- **How it was checked:**
  - `reluva-tool terraglyph run` on an import of the English GSP CD,
    looking at the frames it wrote;
  - the stand-ins' unit tests, `common.unit.windows` and
    `common.unit.windows_more`
    ([windows.md](../../../common/x86/windows.md#sources-and-checks)).

## Open questions

- Whether the logo films can't be skipped, or whether the input that
  skips them doesn't reach the program.
- A white band across the top of TerraGlyph's logo, as it turns red:
  whether the film has it *(seen, not traced)*.
- What the four sound streams play, and whether sound comes out: the
  tool runs with no mixer, so `waveOut` has no device.
- Which settings file it reads, and where it writes.
