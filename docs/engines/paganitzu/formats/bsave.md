# Paganitzu: memory saved by BASIC

> **Status:** decoded · **Code:** `src/engines/paganitzu/formats/bsave.cpp` · **Checked on:** all four releases, 41 files, and seven saved games · **Confidence:** confirmed unless marked

## Overview

The game is written in Microsoft BASIC, whose `BSAVE` writes a piece of
memory to a file and whose `BLOAD` reads it back. The
[rooms](rooms.md), the [tiles](tiles.md) and the [saved games](saves.md)
are such files: arrays of the program's, as they were.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | 0xfd |
| 1 | 2 | The segment the memory was in |
| 3 | 2 | Its offset there |
| 5 | 2 | Its size |
| 7 | the size | The memory |
| after it | 1 | 0, not counted in the size |

The segment and the offset are the author's machine's: the game gives its
own when it loads one *(from the code)*. The saved games all have offset
0x3618, where the game's variables begin.

## In Reluva

`readBsave` gives the memory, and fails when the file is shorter than its
size says. Every reader of such a file uses it.

## Sources and checks

- **Where the facts come from:** Microsoft's published BASIC
  documentation, for what the statements do; the files, for the layout.
- **How it was checked:** every such file of the four releases, and the
  player's saved games, are as long as their headers say.
  `paganitzu.unit.pictures` has made-up ones.
