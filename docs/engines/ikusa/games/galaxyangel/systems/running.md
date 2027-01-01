# Galaxy Angel: running the game's own code

> **Status:** partial · **Code:** `src/engines/ikusa/galaxyangel/host/` · **Checked against:** the program, run in Reluva's x86 emulator · **Confidence:** confirmed unless marked

## Overview

How the game is run: its own program, `GA.exe`, and the engine's
five libraries, in Reluva's x86 emulator, with Windows and DirectX stood
in for ([PLAN.md](../PLAN.md#decisions)). This page says what the code
is, what it asks of Windows, what Reluva gives it, and how far it gets.

## How it works

### The program's parts

All compiled with Visual C++ 6, on 20 July 2002 (`IksSnd.dll` on the 22nd).
Each library writes "(c) 2002 Ikusabune" to the debugger as it's loaded,
and its version record names its maker, 企画デザイン工房 戦船.

| File | Bytes | Base address | MD5 | What's in it *(from the code)* |
|---|---|---|---|---|
| `GA.exe` | 970,813 | 0x400000 | e74fe7bbcdc771d8d5e0234cb2c577de | the game: its screens, its scripts' commands, its battles |
| `IksBase.dll` | 213,053 | 0x62000000 | 558214303f6c040656c1e170b5ae29a7 | [archives](../formats/archives.md), [tables](../formats/tables.md), memory, timers, a log |
| `IksApp.dll` | 131,131 | 0x620e0000 | e61e94e37c0d2fed30894687b7d27c60 | the window, Direct3D's device, the frames |
| `Iks2DGrp.dll` | 688,191 | 0x62080000 | 1fc4e07b2458c1a9f184388e5eb11cd4 | pictures, [text](text.md), the pointer, [movies](../formats/movies.md) |
| `Iks3DGrp.dll` | 524,288 | 0x10000000 | 31ad50a27d824ab1f8563bf457922ba9 | models, scenes, effects |
| `IksSnd.dll` | 127,037 | 0x62040000 | f91613f68c3c1b0f49ed0022b8fc629e | sound and music |

The libraries export C++ classes by their names, which these pages use.

### What it asks of Windows

From the import tables, and the names looked up as it runs:

| Part | By way of |
|---|---|
| Picture | Direct3D 8 (`d3d8.dll`); models read by `d3dxof.dll`, from memory (`Iks3DGrp.dll` 0x1000dd00, 0x1000f8a0, 0x1001bc40) |
| Sound | DirectSound 8, and the Audio Compression Manager (`MSACM32.dll`) for ADPCM ([sound.md](sound.md)) |
| Movies | DirectShow, through `ole32.dll` |
| Text | GDI's fonts ([text.md](text.md)) |
| Files | WinMM's `mmio` calls, with a procedure of the game's own ([archives.md](../formats/archives.md#behaviour)) |
| Time | WinMM's timers. `timeSetEvent` is asked to set an event, over and over (`TIME_PERIODIC` and `TIME_CALLBACK_EVENT_SET`, 0x6200bc48), not to call a function |
| Controls | `GetAsyncKeyState`, `GetKeyState` and the mouse. The Japanese input method is switched off (`ImmDisableIME`, 0x406272) |

Nothing in what it imports, or in its text, looks for a CD
*(seen, not traced)*.

### How it goes

- It plays the publisher's logo, a movie, then shows its title screen, and
  answers the mouse. The screens behind its four buttons work: a new game,
  the saved games, the settings, and the way out, which asks first and then
  ends the program with exit code 0.
- A new game plays two [movies](../formats/movies.md), then its prologue, and gets to the first conversation, its
  portrait and background drawn. It writes `save\ga00.sav` on the way, by
  way of `save\ga00.tmp`.
- The conversation goes on through the first choices to the first battle,
  with a page before it where the game can be saved and the settings changed.
- The battle is in 3D, and `d3dxof.dll` is first called as it loads. The
  ships fight with no orders given, and can win it so. It ends with the
  story going on.
- Without the voices' files, or without the movies' (`gadat100.pak` apart),
  it goes just as far.
- With DirectShow missing, a movie is passed over, and its file isn't
  opened.

## In Reluva

`GameProcess` sets up a PC and runs the program on it; `Player` runs that
on a thread of its own, and the engine shows its frames and passes the mouse
and keys on. The PC is:

- [a Japanese one](../../../../../common/x86/windows.md#a-japanese-pc-setlanguage),
  whatever the real one is, with Windows XP's calls, a host thread for each
  of the program's, [Direct3D 8](../../../../../common/x86/directx.md#direct3d-8)
  and DirectSound 8;
- with the game's folder as its drive C:. What the program writes goes to
  Reluva's folder for the game's saves, and is read back from there first, so
  the imported files are never changed;
- with [DirectShow](../../../../../common/x86/directshow.md) for the
  [movies](../formats/movies.md#in-reluva), and with
  [`d3dxof.dll`](../../../../../common/x86/dxfile.md) for the battles' models.

Frames are held to 60 a second, a screen's usual rate. When Reluva's window
loses focus the program stops, its clock with it. Closing the window asks
first, as what the game hasn't saved is lost.

What the game's sound card plays goes to Reluva's mixer
([sound.md](sound.md#in-reluva)).

`reluva-tool ikusa run <game folder>` runs the game with no window, clicking
and pressing keys at the frames given. With `-fixed-clock` the time goes by
the instructions run, and 1/60 of a second for each frame, so a run repeats
exactly; `-wav` then keeps what it plays.

### Speed

On a computer with four processors, with nothing holding it back, the
conversations run at 130 to 220 frames a second. The first battle runs at
about 115 as it opens, and 29 to 67 in the thick of it. There, a frame is
about 18 ms of the game's own instructions and 12 ms of drawing. Reluva shows
a frame one late (`presentLate`), so the two go on at once. Loading the battle
takes about 11 seconds.

## Sources and checks

- **Where the facts come from:** the import tables and code of version
  1.00's program and libraries; the program as Reluva runs it. Running it
  without the voices or the movies was tried in an earlier trial.
- **How it was checked:** played with the mouse in Reluva's window, from the
  title screen to the first conversation, and paused, gone on with and left;
  from there to the first battle, won, by `reluva-tool ikusa run`. Both are
  recorded by the [game-files test](../TESTING.md#the-game-files-test). The pictures were
  looked at by eye, not compared with the original running.

## Open questions

- Whether later battles need calls that the first doesn't.
- What `Iks2DGrp.dll` looks `DirectXFileCreate` up by name for: the models
  seen are read by `Iks3DGrp.dll`.
