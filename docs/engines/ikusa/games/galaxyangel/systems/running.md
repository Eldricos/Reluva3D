# Galaxy Angel: running the game's own code

> **Status:** not started · **Code:** none yet · **Checked against:** the program, run by a trial host in Reluva's x86 emulator · **Confidence:** confirmed unless marked

## Overview

How the game is to be run: its own program, `GA.exe`, and the engine's
five libraries, in Reluva's x86 emulator, with Windows and DirectX stood
in for ([PLAN.md](../PLAN.md#decisions)). This page says what the code
is, what it asks of Windows, and how far it gets.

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
| Picture | Direct3D 8 (`d3d8.dll`); models from `d3dxof.dll` |
| Sound | DirectSound 8, and the Audio Compression Manager (`MSACM32.dll`) for ADPCM |
| Movies | DirectShow, through `ole32.dll` |
| Text | GDI's fonts ([text.md](text.md)) |
| Files | WinMM's `mmio` calls, with a procedure of the game's own ([archives.md](../formats/archives.md#behaviour)) |
| Time | WinMM's timers. `timeSetEvent` is asked to set an event, over and over (`TIME_PERIODIC` and `TIME_CALLBACK_EVENT_SET`, 0x6200bc48), not to call a function |
| Controls | `GetAsyncKeyState`, `GetKeyState` and the mouse. The Japanese input method is switched off (`ImmDisableIME`, 0x406272) |

Nothing in what it imports, or in its text, looks for a CD
*(seen, not traced)*.

### What the emulator lacks

| Part | Missing |
|---|---|
| Text | a Japanese code page: `GetACP`, `IsDBCSLeadByte`, `IsDBCSLeadByteEx`, `CharNextExA`, `CharPrevExA`, `CharLowerBuffA` |
| Fonts | `GetGlyphOutlineA`, with the font's size, its `GetObjectA` and its `GetTextMetricsA` in agreement |
| Files | `mmioInstallIOProcA`, `mmioSendMessage`, and opening a file through such a procedure |
| Timers | setting an event: the event's handle is called as a function, so the program stops or faults |
| Movies | MPEG-1 |
| Models | `DirectXFileCreate`; not called as far as the trial went |
| Small calls | `UuidCreate`, `UuidCompare`, `PtInRect`, `UnionRect`, `SetFileAttributesA`, `CreateDirectoryA`, `GetObjectType`, `SetMapMode` |
| Not called in the trial | `FatalAppExitA`, `GetTempPathA`, `ReadProcessMemory`, `SetLastErrorEx`, `WindowFromPoint` |

It also needs what the emulator has but gives only when asked: a host
thread for each of the program's, Windows XP's calls, Direct3D 8 and
DirectSound 8.

### How far it gets

With rough stand-ins for the above in the trial host:

- It shows its title screen about two seconds after starting, and
  answers the mouse.
- A new game plays its prologue and gets to the first conversation, its
  portrait and background drawn. It writes `save\ga00.sav` on the way.
- It draws 60 to 160 frames a second on a computer with four processors.
- Without the voices' files, or without the movies' (`gadat100.pak` apart),
  it goes just as far.
- Nothing was played aloud, no movie was shown, and no battle was reached.

## In Reluva

Not done yet: the engine recognises the game and imports it, and doesn't run it.

## Sources and checks

- **Where the facts come from:** the import tables and code of version
  1.00's program and libraries; the trial.
- **How it was checked:** the trial host was thrown away, as its stand-ins
  were too rough to keep. Its pictures were looked at by eye, not compared
  with the original running.

## Open questions

- Whether the battles need calls that the way to the first conversation
  doesn't.
- Which way models are read: `Iks3DGrp.dll` imports `DirectXFileCreate`,
  and `Iks2DGrp.dll` looks it up by name.
