# Star Trek: Starfleet Academy: scripts (`.INT`)

> **Status:** partial · **Code:** `src/engines/stacademy/formats/scripts.h` · **Checked on:** English 1.00, all 76 scripts · **Confidence:** confirmed unless marked

## Overview

`SCRIPTS` in `data.dat`: the whole game but its flight model. The missions
(`M<nn>X`), the story between them (`G<nn>X`), menus and logs are programs
for a stack machine, the one Interplay's Fallout has, with over
300 instructions of its own. `CSHIP.INT` isn't one: it's a text of ships' names.

## Layout

Big-endian. Places are from the file's start, but those of texts from the
start of their table.

| Offset | Size | Field |
|---|---|---|
| 0 | 42 | Code that starts any script, the same in all |
| 42 | 4 | How many procedures |
| 46 | 24 each | The procedures (below) |
| | | Names: of procedures and of variables shared between scripts |
| | | Strings |
| | | The code, to the file's end |

### A procedure

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Its name |
| 4 | 4 | Flags: 1 timed, 2 conditional, 4 imported, 8 exported, 0x10 critical |
| 8 | 4 | The time it's called at: 0 in the files |
| 12 | 4 | Its condition's code, or 0 |
| 16 | 4 | Its code; 0 if imported |
| 20 | 4 | How many arguments it takes |

### A table of texts

Its length (u32; 0xffffffff if it's empty, with nothing after), then texts,
each a word of length, the letters, and zeros to an even size; then
0xffffffff.

### Instructions

Each is a word with its top bit set. Four have 32 bits after them, which
they put on the stack:

| Code | Puts |
|---|---|
| 0xc001 | A whole number |
| 0xa001 | A float |
| 0x9001 | A string: a name before 0x8014 to 0x8017, which are on shared variables and procedures |
| 0x9801 | A string made while running: in none of the files |

The rest take what they need from the stack. The program knows 0x8000 to
0x818e; the scripts use 283 of them. Up to 0x804b they are
the language's own (jumps, calls, variables, sums, comparing). The others
are the game's: windows and buttons, ships, hails, films, the log.

A jump's place is pushed before it: always a plain number, so that every
jump can be followed without running the script.

## In Reluva

`readScript` and `disassemble`. Names up to 0x804b are as published for
Fallout; the game's own instructions are named as the program's messages
about wrong arguments name them ("Invalid type given to loadship"). One
without a message, or whose message doesn't name it, is shown by its number
(`op_804d`). The viewer's Text page and `reluva-tool stacademy show` list a
script. The game's program runs them: Reluva doesn't.

## Sources and checks

- **Where the facts come from:** the published
  [description](https://fodev.net/files/fo2/int.html) of Fallout's
  scripts, the files, and the instructions' handlers, set in a table at
  0x5d9780.
- **How it was checked:** every script is instructions to its last byte, and
  in all of them each name, string, procedure and jump is where it's said to
  be (`stacademy.gamedata.files`).

## Open questions

- What the instructions shown by number do; and for the others, which
  arguments they take, but for what a script's use of them shows.
