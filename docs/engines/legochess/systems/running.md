# LEGO Chess: running the game's own program

> **Status:** partial · **Code:** `src/engines/legochess/host/`, `src/engines/legochess/play_settings.cpp`, `src/engines/legochess/tools/run.cpp` · **Checked against:** the original program running in Reluva's x86 emulator, and its code · **Confidence:** confirmed unless marked

## Overview

The game is played by its own program, `Lego Chess.exe`, in Reluva's x86
emulator, with Windows and DirectX stood in for
([PLAN.md](../PLAN.md#decisions)). This page says what the program asks of
the PC it runs on, and how Reluva gives it that. Addresses are in the
English 2.05 program.

## How it works

### Its renderers and their settings

The program draws through one of its plug-ins, from a table of names
(0x47d198). Each lists its drivers, their devices and the screen sizes
they have, all of 16 bits a pixel:

| Plug-in | Driver | Rank | Device | Sizes |
|---|---|---|---|---|
| DirectX | `D3D 4MB+` | 10 | `Microsoft Direct3D Hardware acceleration through Direct3D HAL`, or its `RGB Software Emulation` | 640x480, 800x600, 1024x768 |
| Glide | `Glide Custom Driver (KLIB)` | 80 | `Hardware Acceleration Through Native Plug-In` | 512x384, 640x400, 640x480, 800x600 |
| Software | `Krisalis Software Driver (KLIB)` | 0 | `Software ARGB Rendering Through Native Plug-In` | 640x480, 800x600, 1024x768, and each at half height |

- **Choosing** is done by a dialog the program shows when started with
  `/video` (0x409cbd), which the readme calls *LEGO Chess Configuration*.
- **The choice is kept** in the user's registry, under
  `Software\LEGO Chess` (read at 0x455a80, written at 0x455b40), as four
  binary values, each taken only at its own size (0x448b60, 0x4496a0):

| Value | Bytes | What |
|---|---|---|
| `Video Drivers` | 584 | The list of drivers: how many, which is chosen, then each, starting with its name |
| `Video Devices` | 1,288 | The chosen driver's devices, the same way |
| `Video Settings` | 12 | Three numbers: 0, 1, 1 as the dialog leaves them. The first is a window in place of the full screen *(inferred)* |
| `Video Mode` | 32 | The width at byte 20, the height at 24, the bits a pixel at 28 |

- **Read back,** a list that isn't the one the program makes on this PC is
  only searched for the chosen name (0x448cb8, 0x448d8d).
- **With no choice kept,** it takes 640x480 and the driver of the highest
  rank (0x4496f3, 0x44ae35).
- **What they look like:** DirectX and Glide smooth the textures; Software
  doesn't, and its message boxes in a game are black where the others'
  show the board through them. A recording of the original has both of
  Software's ways *(confirmed)*.
- **The two characters beside the board** are films, drawn without their
  background: each pixel of exactly the colour 0x808090 is left clear
  (0x4011d2).

### Which Windows it's on

On Windows NT and what followed it (`GetVersionExA`, platform 2), the
program:

- passes over the DirectX plug-in (0x450df5, 0x450e45), so if that's the
  only one there it stops for want of a driver;
- reads the keys and the mouse with `GetAsyncKeyState` in place of
  DirectInput (0x453550, 0x453810).

### Its CD

It looks for the CD only if the PC has a drive A:
([game-files.md](game-files.md#without-the-cd)).

### Its films

The start-up plays three (0x40bde0):

- **LEGO Media's logo** can't be skipped (0x40756e says so).
- **Krisalis's logo and the introduction** are skipped by Space and
  nothing else (0x448302).

### Its input

- It doesn't keep what happened, only looks at which buttons and keys are
  held: from over a hundred places for the mouse (0x453810), several times a
  frame. A click shorter than a frame can be missed.
- In places it waits for a button or a key to be let go, looking again and
  again and showing no frame meanwhile (0x40be87, 0x40bf6b, 0x4129bf);
  after an arrow, without looking for messages either (0x4535c0).
- What each key does is in [controls.md](controls.md).

### Its sounds

Effects and speech are DirectSound's; the music, four MIDI files, is played
as a MIDI stream (`midiStreamOut`, 0x4118e6, 0x411bb2).

## In Reluva

- **The process** (`GameProcess`): 512 MB, its threads on host threads,
  which MIDI streams need.
- **Windows 98 Second Edition,** so that the DirectX renderer is there.
- **Two drives:** C: is the game's folder, and what the program writes there
  goes to the game's save folder: its players and their games, in
  `profiles`. A: is the game's folder again, as the CD, which an import
  makes it.
- **The registry** has the four values above, made from the *Renderer* and
  *Resolution* settings: each list with one entry, the one chosen, found by
  its name. Glide goes to 800x600 at most.
- **The machine** has a 3dfx card only when Glide is chosen.
- **A thread of its own** (`Player`): the program runs on it, and the
  engine shows its last frame. Losing focus, or Pause/Break, holds the
  program, its clock and its sound, unless a network game is open
  ([network.md](network.md)).
- **A printer,** whose pages are kept as pictures
  ([certificates.md](certificates.md)).
- **The music's instruments** are Reluva's own General MIDI set, or a sound
  font or DLS file the player chooses (*Music Instruments*).
- **Starting from a saved game** isn't offered: all the program's command
  line knows is `/video` (0x409cc2), and it loads a save only from its
  own menu.
- **Input** (`InputQueue`) is held back so that the program sees each
  change: a button or a key changes once a frame at most. Where the
  program waits without frames it changes after 100 ms, once the program
  has looked for messages, or asked for a key or a button, 100 times since
  the last frame. Looks have to be
  counted as time alone doesn't tell: the program looks in the middle of
  a frame too, a few times, and at four frames a second a press was let go
  of again before it was seen.
- **The end:** the program's own exit ends the engine. If it stops after
  a message, the launcher shows the message.

### The three renderers compared

Each played at once with the others, from the start to the board, for 32
seconds on a computer of four processors, at 640x480:

| Renderer | Frames a second |
|---|---|
| DirectX | 46 |
| Software | 40 |
| Glide | 15 |

DirectX alone gives 57 over a whole short game. It's the default, as the
fastest and the best looking.

### Trying it

```bash
reluva-tool legochess run <game folder> -save <folder> -shots <folder> \
    -click 500@320,240 -key 3000@space -until 10000
```

runs the program with clicks and keys at times of its clock, and keeps
pictures. `-fixed-clock 20000` has the clock follow the instructions, so a
run repeats exactly. `-control` takes commands from standard input
instead, one a line, each answered: a click, a key, a picture, a look at
the program's memory. It's for a script that plays by what it sees.

## Sources and checks

- **Where the facts come from:** the program's code, at the addresses
  given; the lists it saves from its own dialog, run in the emulator; its
  `readme.txt`.
- **How it was checked:** `legochess.gamedata.play` makes a player, plays
  three moves of a game for two, saves, starts again, loads and mates,
  on a clock that repeats exactly. The same was done in the app itself, with
  DirectX at 640x480 and Software at 1024x768 ([TESTING.md](../TESTING.md#last-checked)).
- `legochess.unit.play_settings` and `legochess.unit.input_queue`
  check the settings and the input on their own.

## Open questions

- What the numbers after each name in the two lists are.
- Whether the three renderers looked as they do here on the hardware of
  the time. Software does in the one recording compared
  ([TESTING.md](../TESTING.md#last-checked)); DirectX and Glide haven't been.
- How loud the music was against the effects.
