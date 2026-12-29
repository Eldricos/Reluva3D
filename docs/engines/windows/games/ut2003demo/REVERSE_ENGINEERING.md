# Unreal Tournament 2003 Demo: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code,
  nor from any of Unreal's engine source, which isn't used.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and
  may not be used.

## Sources

- **The demo's files**, as its installer leaves them, unpacked from
  `ut2003demo2206.exe`: `System/UT2003.exe`, its libraries, and
  `Help/ReadMe-Demo.int.txt`. The record's signatures come from
  `reluva --hash`.
- **Its program and libraries**, scanned with `reluva-tool
  windows-needs`: 44 functions missing, among them the clipboard,
  menus and common dialogs of its editor's windows, which the game
  itself doesn't call.
- **The demo run in Reluva**, with `reluva-tool windows run`, its
  pictures saved as it went, its `-trace` of the stand-ins called, and
  the demo's own log.
- **Microsoft's pages** for each call added
  ([the stand-ins](../../../../common/x86/windows.md#windows-xps-calls-providexpcalls)).

## Methods

Each run ended at the first call that wasn't there, or the demo's own
error box, whose text Reluva's output gives. The stops, in order:

- **No room.** At 64 MB the program had no room, and the native
  functions of its libraries didn't fit: `-memory 512 -natives 8192`.
- **`FindWindowExA`**, called at the start to find the log window of a
  copy already running.
- **An exit without a word.** The log was empty and the program called
  `exit(1)`. The trace, with the text of each argument, showed
  `Assertion failed: !GAutoRegister` formatted just after Core.dll
  loaded `C:\System\Engine` by its path. That loaded a second copy of a
  DLL the program imports, whose start-up would register its classes
  again *(inferred)*. With `LoadLibraryA` giving the module already
  loaded from that path, as Windows does, the assertion is gone.
- **`GetProcessWorkingSetSize`**, then **`GetClassInfoExW`**, asked for
  the system's classes. The demo's error box gave `GetClassInfoExW(
  NULL, WinBaseClass, &Cls )` failing, and the trace showed which:
  `SysTabControl32`, then `RICHEDIT`, after a `LoadLibrary` of
  RICHED32 it didn't check.
- **`GlobalAddAtomW`**, then an SSE instruction: Engine.dll needs a
  processor with SSE, so the record gives a Pentium III.
- **`SetKeyboardState`** and **`RegisterHotKey`**, as its window takes
  the focus. After those, the intro and the menus.
- **The mouse.** A click went elsewhere. The demo reads the mouse's
  motion through DirectInput, buffered, and moves its own pointer by it
  times `MenuMouseSens`. Moving to the corner first, then by the
  target's place over 1.25, lands on it.
- **Its copy of memory.** Run with `RELUVA_COUNT=1` into a match, the
  counts' samples put 2.2% of the instructions in `UT2003.exe+37f0`
  (the most are the software OpenAL's mixer in `DefOpenAL32.dll`, 16%,
  and Ogg Vorbis' decoding). Read with `pe-disasm`, it's a copy of
  `count` bytes forwards, cdecl, returning nothing, by MMX or by `REP
  MOVSD` after a flag it reads, 512 bytes up to the next function at
  `+39f0`. The record names it for `memcpy-forward`, by the MD5 of
  those 512 bytes.

## The tools

| Command | What it does |
|---|---|
| `reluva-tool windows run` | Plays a record's game, or any program, without a window, with keys and clicks at set times, pictures saved, and `-trace` ([the engine's tools](../../README.md#tools)) |
| `reluva-tool windows-needs` | What a program needs of Windows, by its imports and instruction sets |
| `reluva --hash` | A file's signature for a record |

## Working files not included

The traces, the logs and the pictures saved from runs, which hold the
demo's text and its pictures, stay out of the repository.
