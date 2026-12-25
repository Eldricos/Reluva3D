# Paganitzu: rooms (`.007`)

> **Status:** decoded · **Code:** `src/engines/paganitzu/formats/rooms.cpp` · **Checked on:** all four releases · **Confidence:** confirmed unless marked

## Overview

One file for each part has all its rooms as they start. A room is one
screen of 16 x 12 cells, with a number in each for the kind of thing that's
there. The numbers mean different things in each part.

## Layout

[Saved memory](bsave.md) of a BASIC array: 24 rooms in Parts 1 and 2, and 30
in Part 3, of 193 words each. BASIC counts from 0 and the game from 1, so
word 0 is unused; the cells follow, row by row from the top left.

| Rooms | What they are |
|---|---|
| 0 | Empty, but in Part 3 a room |
| 1 to 20 | The part's 20 rooms |
| 21 | A table: the cells, 1 to 192, in the order a room appears |
| 22 | A table: how far right each cell is on the screen, 53 + 16 a column |
| 23 | A table: how far down, 16 a row |
| 24 | Part 3: empty |
| 25 to 29 | Part 3: rooms |

### Part 1's things

From the routine that draws a cell, at `0986:1f1f` in `paga1.002`. A tile's
number is its place in the [room tiles](tiles.md).

| Number | Tile | What it shows |
|---|---|---|
| 0, 45 | 27 | Nothing; a room has a 45 over Al's start, or none |
| 1 to 4, 5 to 8 | 37 to 40, twice | Four kinds of wall |
| 9 | 18 | A key |
| 10 | 30 | A gem |
| 11 | 28 | A boulder |
| 12 | 4 | A puff of dust |
| 13 to 18, 19 to 24 | 65 to 70, 71 to 76 | Pipes on a wall, and in the open |
| 25 to 28 | 77, 79, 81, 82 | The ends of pipes |
| 29 to 37 | 47 to 63, odd ones, in no plain order | Water |
| 38 to 41 | 41 | A spider |
| 42 | 91 | The way out; 100, with the same tile, in one saved game |
| 43 | 92 | Spikes |
| 44 | 10 | A snake |
| 46 | 26 | Rubble |
| 47 | 25 | Where Al starts |
| 48 | 90 | A small red corner |
| 49 | 27 | Three upright lines, 4, 8 and 12 pixels across |
| 71 to 82 | 27 | Nothing: twelve hidden things |

No room has 12, 48 or 49.

### Part 2's things

From `0cee:22da` in `paga2.002`.

| Number | Tile | What it shows |
|---|---|---|
| 0, 32 to 35, 37 to 39, 66 | 99 | Nothing; where creatures start, for some |
| 1 to 16 | 42 to 45 | Four kinds of wall |
| 17 to 25 | 58 to 74, even ones | Lava |
| 26 | 92 | Rubble |
| 27 | 46 | A gem |
| 28 | 76 | A key |
| 29, 36 | 51 | Something small and yellow |
| 30 | 98 | A golden mask |
| 31 | 49 | A boulder |
| 40 to 43 | 4, 8, 6, 10 | A creature of fire, each way it faces |
| 44 to 53, 68 to 77 | 36, 37 | Burners in the floor, and in the ceiling |
| 54 to 58, 59 to 63 | 94, 95 | Levers from the ceiling, leaning left and right |
| 78 to 82, 83 to 87 | 96, 97 | Levers from the floor, leaning left and right |
| 65, and 64, 100 | 89 | The way out |
| 67 | 93 | Where Al starts |
| 88 to 91 | 77 to 80 | A sign |

No room has 37 to 39, 64 or 100.

### Part 3's things

From `0bc7:2437` in `paga3.002`.

| Number | Tile | What it shows |
|---|---|---|
| 0, 38 to 48, 55 | 99 | Nothing; where Al (39) and the creatures start |
| 1 to 9, 10 to 19 | 30 to 38, 39 to 48 | Walls, and vines |
| 20 to 28 | 74, then 58 to 72, even ones | Pink ooze |
| 29 | 25 | A gem |
| 30 | 49 | A block |
| 31 | 86 | A statue with a yellow ball: the way out |
| 32 to 37, 51 to 54 | 56, 57, 90 to 93, 98, 56, 57, 98 | Other statues, with a ball of some colour or none |
| 49, 50 | 88, 84 | Rubble, red and blue |
| 56 | 89 | A white stone |

No room has 55.

What a thing shows is told by its picture; what it does is for the pages of
the game's rules, once those are read.

## Behaviour

- **A room appears** a cell at a time, in table 21's order, after the last
  one was taken away in the opposite order *(from the code)*.
- **Moving scenery** (Part 1's 25, 26 and 29 to 37, Part 2's 17 to 25, Part
  3's 20 to 28) shows its tile and the one after it by turns.
- **Part 1's hidden things** are noted as the room starts and then taken
  out of it: a number a room has is there twice, as a pair. Room 8 has
  all twelve, and rooms 9, 14 and 18 have 71. *(from the code)*
- **Part 1's room 17 is dark:** each cell is drawn as if it held nothing.
- **When a room starts,** the game's own numbers for what moves (Al, the
  creatures) leave the cell they start in.

## In Reluva

`Rooms` reads the file, and fails if the tables aren't these. `tileOf` has
the three parts' tables, and `drawRoom` draws a room as the file has it:
Part 1's room 17 lit, everything where it starts and nothing moving.

`reluva-tool paganitzu room` writes a room's picture, or a saved game's, and
prints its numbers; the data viewer's first page shows each room, and with N
the numbers over it.

## Sources and checks

- **Where the facts come from:** each part's routine that draws a cell,
  followed for every number from 0 to 129; Part 1's that starts a room, at
  `0000:0555`; ModdingWiki's
  [level page](https://moddingwiki.shikadi.net/wiki/Paganitzu_Level_Format),
  by K1n9_Duk3, for the 16 x 12 numbers.
- **How it was checked:** all 66 rooms were started in the original, in
  DOSBox, and its screen compared with `reluva-tool`'s picture cell by
  cell. Of 12,672 cells, 11,869 were the same. Each of the others was
  looked into: scenery in its second picture, Al or a creature on the move,
  a gem or a statue's ball shining, a message over it, or room 17's dark.
  Six rooms were compared the same way in CGA.

## Open questions

- What sets walls that look the same apart (Part 1's 1 to 4 and 5 to 8,
  Part 2's 1 to 16).
- In Part 2's room 3, two levers leaned the other way from the file's when
  the room started, and a burner was lit.
- What Part 3's rooms 0 and 25 to 29 are for.
