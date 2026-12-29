# Flight Unlimited Demo: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and
  may not be used.

## Sources

- **The demo's files**, as its installer leaves them: `FLIGHT.EXE` (its
  date stamp August 1996), `README.TXT` and `SETUP.INS`. The record's
  signatures come from `reluva --hash`.
- **Its program**, read with `reluva-tool pe-disasm` and scanned with
  `reluva-tool windows-needs`.
- **The demo run in Reluva**, with `reluva-tool windows run`, its
  pictures saved as it went.

## Methods

- **The parts.** `windows-needs` named host threads, the era's GDI and
  the settings files' calls (`GetPrivateProfileIntA` among them). The
  8-bit modes came from a run: its first picture was half the width, in
  the wrong colours, and DirectDraw's log showed it taking a 16-bit
  mode from the list.
- **The exit list.** Quitting ended in a call to address 0. Tracing back
  from it with `pe-disasm`:
  - the exit function (0x5051c2) calls its list (0x4d3d8f) at 0x5051c5;
  - the list's last entry (0x41056c) shows the two screens of the full
    game and empties the window's messages (0x4d29f4);
  - that finds the WM_QUIT, and the message loop (0x4d28c0) calls exit
    again.

  The record's `exitListCall` is 0x5051c5, and the run then ended
  cleanly.

## The tools

| Command | What it does |
|---|---|
| `reluva-tool windows run` | Plays a record's game, or any program, without a window, with keys and clicks at set times and pictures saved ([the engine's tools](../../README.md#tools)) |
| `reluva-tool windows files` | Lists a folder's files, for a record's signatures |
| `reluva-tool windows-needs` | What a program needs of Windows, by its imports |
| `reluva-tool pe-disasm` | Disassembles a program's code at an address |

## Working files not included

The disassembly and the pictures saved from runs, which hold the demo's
code and its pictures, stay out of the repository.
