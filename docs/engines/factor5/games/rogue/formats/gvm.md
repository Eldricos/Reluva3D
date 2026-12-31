# Rogue Squadron 3D: the missions' scripts (`gvm`)

> **Status:** partial · **Code:** `src/engines/factor5/formats/script.cpp` · **Checked on:** English 1.3, all 20 files · **Confidence:** inferred unless marked

## Overview

The parts and the names are read; the instructions aren't.

Each mission's logic, compiled, in `data/level/lv_N/`: when waves come,
what's said, what wins and loses.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | 8 |
| 4 | 4 | 0 |
| 8 | 4 | 32: where the script is |
| 12 | 4 | Its size, to the file's end |
| 16 | 16 | Its name |

### The script

Places are from its start.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `0x81F55347` |
| 4 | 4 | 48: where the program is |
| 8 | 4 | Where the names are |
| 12 | 8 | Two more places |
| 20 | 28 | Not worked out; 1024 and 256 among them, the sizes of its stack and memory *(guessed)* |

**Names:** a list of 4-byte places counted from its own start, ended by
-1; at each, a 4-byte place in the program and a name ending in a zero:
the routines the game calls. Further on are the names of the
[level's objects](dat.md) the script speaks of.

**The program** is of 2-byte instructions, some with numbers after them,
that work on registers.

## In Reluva

`factor5::parseMissionScript`. `reluva-tool factor5 formats` gives a
script's size and how many names it has.

**The instructions aren't read.** The hosted game runs them by its own
code, so nothing needs them. The interpreter in the program would tell
what each does; that's work for a native engine
([PLAN.md](../PLAN.md#two-ways-to-play-the-game)).

## Sources and checks

- **Where the facts come from:** the files' bytes.
- **How it was checked:** every file's parts are inside it and its names
  are words. `factor5.unit.formats` reads a script built in the test.

## Open questions

- The instructions, and the two places at 12.
