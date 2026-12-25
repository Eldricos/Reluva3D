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
| 0 | Empty, but in Part 3 a room much like 12, which the game never shows |
| 1 to 20 | The part's 20 rooms |
| 21 | A table: the cells, 1 to 192, in the order a room appears |
| 22 | A table: how far right each cell is on the screen, 53 + 16 a column |
| 23 | A table: how far down, 16 a row |
| 24 | Part 3: empty |
| 25 to 28 | Part 3's [other world](../systems/al.md#the-other-world): 27 is room 13's, 28 room 19's, 26 room 20's, and 25 every other room's (`0000:916f` in `paga3.002`) |
| 29 | The second half of Part 3's [room 20](../systems/room-events.md#part-3s-last-room) |

### Part 1's things

From the routine that draws a cell, at `0986:1f1f` in `paga1.002`. A tile's
number is its place in the [room tiles](tiles.md). What each does in full is
on the pages on [Al](../systems/al.md) and the
[creatures](../systems/creatures.md).

| Number | Tile | What it is | What it does |
|---|---|---|---|
| 0 | 27 | Floor | Nothing |
| 1 to 4 | 37 to 40 | Four kinds of wall | Stops everything |
| 5, 6 | 37, 38 | The first two again | Breaks when Al goes for it, and leaves a gem |
| 7, 8 | 39, 40 | The other two again | Breaks when Al goes for it |
| 9 | 18 | A key | Taken; the last one opens the way out |
| 10 | 30 | A gem | Taken, for points |
| 11 | 28 | A boulder | Al pushes it |
| 12 | 4 | A puff of dust | In no room, and put in none |
| 13 to 18 | 65 to 70 | Pipes on a wall | Stop everything |
| 19, 20 | 71, 72 | Straight pipes in the open | Stop everything, until a spider trapped beside one turns it into a gem |
| 21 to 24 | 73 to 76 | Bent pipes in the open | Stop everything |
| 25 to 28 | 77, 79, 81, 82 | The ends of pipes | Stop everything |
| 29 to 37 | 47 to 63, odd ones, in no plain order | Water | Stops everything but a boulder, which fills it |
| 38 to 41 | 41 | A spider | Follows walls, each number starting another way; kills Al beside it |
| 42 | 91 | The way out, shut | Stops everything until the last key is taken; it's 100 then, with the same tile |
| 43 | 92 | Spikes | A spear rises when Al is above |
| 44 | 10 | A snake | Turns Al to stone if it sees him in its row |
| 45 | 27 | A wall that isn't drawn; a room has one over Al's start, or none | Stops everything |
| 46 | 26 | Rubble | Stops everything but Al, who treads it away |
| 47 | 25 | Where Al starts | |
| 48 | 90 | The wig | Taken. In no room: it's put there in play |
| 49 | 27 | A spear's shaft: three upright lines, 4, 8 and 12 pixels across | Stops everything. In no room: spears leave it |
| 71 to 82 | 27 | Pads, not drawn, in pairs | Al on one is moved to the other |

### Part 2's things

From the routine that draws a cell, at `0cee:22da` in `paga2.002`, and the one
that starts a room, at `0000:0756`. What each does in full is on the pages on
[Al](../systems/al.md#part-2s-things) and the
[creatures](../systems/creatures.md).

| Number | Tile | What it is | What it does |
|---|---|---|---|
| 0 | 99 | Floor | Nothing |
| 1 to 4 | 42 to 45 | Four kinds of wall | Stops everything |
| 5 to 8, 9 to 12 | 42 to 45, twice | The same four, twice | Breaks when Al goes for it, and leaves a gem, a key, an amulet or a mask, in turn |
| 13 to 16 | 42 to 45 | The same four | Breaks when Al goes for it |
| 17 to 25 | 58 to 74, even ones | Lava | Stops everything but a boulder, which it swallows |
| 26 | 92 | Rubble | Stops everything but Al, who treads it away |
| 27 | 46 | A gem | Taken, for points |
| 28 | 76 | A key | Taken; the last one opens the way out |
| 29 | 51 | An amulet | Taken; Al can put it down, and it [goes off](../systems/al.md#part-2s-amulets) |
| 30 | 98 | A golden mask | A life |
| 31 | 49 | A boulder | Al pushes it |
| 32 to 35 | 99 | A crawler: up, down, left and right | Follows walls, and kills Al beside it |
| 36 | 51 | An amulet with a wraith in it | As 29, and the wraith comes out as it goes off |
| 40 to 43 | 4, 8, 6, 10 | A wraith: up, down, left and right | Follows walls, moves levers, and kills Al beside it |
| 44 to 52 | 36 | Burners in the floor | Flame into the cell above |
| 54 to 58, 59 to 63 | 94, 95 | Levers on the ceiling, up and down | Each lights the floor's burner ten below it |
| 65 | 89 | The way out, shut | Stops everything until the last key is taken; it's 100 then, with the same tile. 64 looks the same and never opens |
| 67 | 93 | Where Al starts | |
| 68 to 76 | 37 | Burners in the ceiling | Flame into the cell below |
| 78 to 82, 83 to 87 | 96, 97 | Levers on the floor, up and down | Each lights the ceiling's burner ten below it |
| 88 to 91 | 77 to 80 | A sign | Stops everything |

37 to 39 and 66 show the floor's tile; 53 and 77 a burner that never burns. No
room has 37 to 39, 64 or 100.

### Part 3's things

From the routine that draws a cell, at `0bc7:2437` in `paga3.002`, and the one
that starts a room, at `0000:046c`. What each does in full is on the pages on
[Al](../systems/al.md#part-3s-things) and the
[creatures](../systems/creatures.md).

| Number | Tile | What it is | What it does |
|---|---|---|---|
| 0 | 99 | Floor | Nothing |
| 1 to 9, 10 to 19 | 30 to 38, 39 to 48 | Walls, and vines | Stops everything |
| 20 to 28 | 74, then 58 to 72, even ones | Pink ooze | Stops everything, but not a shot; a red ball takes a cell of it away |
| 29 | 25 | A gem | Taken, for points; the last one opens the way out |
| 30 | 49 | A boulder, square | Al pushes it |
| 31 | 86 | The way out, shut: a statue with a yellow ball | Stops everything until the last gem is taken; it's 90 to 100 then, by its picture |
| 32, 52 | 56 | A statue with a red ball | Al takes it. The first stays where it is; the second can then be pushed |
| 33, 53 | 57 | The same with a blue ball | The same |
| 34 to 37 | 90 to 93 | A one-way passage: up, left, down and right | Bars a step the other way; a blue ball turns it |
| 39 | 99 | Where Al starts | |
| 40 | 99 | A shooter | Kills Al beside it or in its sight |
| 41 to 48 | 99 | Worms, or devils in the other world, eight ways | Follow walls. A worm pushes Al, a devil sends him back |
| 49 | 88 | A wall; room 20 has some that move | Stops everything |
| 50 | 84 | Rubble | Stops everything but Al, who treads it away |
| 51 | 98 | A statue with no ball | Stops everything |
| 54 | 98 | The same, loose | Al pushes it; it breaks beside another statue |
| 56 | 89 | A grate | Stops everything |

38 and 55 show the floor's tile; no room has 55.

The other world has the same numbers, but other
[tiles](tiles.md): `.016` for EGA and `.017` for CGA.

## Behaviour

- **A room appears** a cell at a time, in table 21's order, after the last
  one was taken away in the opposite order *(from the code)*.
- **Moving scenery** (Part 1's 25, 26 and 29 to 37, Part 2's 17 to 25, Part
  3's 20 to 28) shows its tile and the one after it by turns.
- **Part 1's pads** are noted as the room starts and then taken out of it:
  a number a room has is there twice, as a pair. Room 8 has all twelve, and
  rooms 9, 14 and 18 have 71.
- **Part 1's room 17 is dark:** each cell is drawn as if it held nothing,
  until [its light is let in](../systems/room-events.md#room-17-the-dark).
- **When a room starts,** the game's own numbers for what moves (Al, the
  creatures) leave the cell they start in. In Part 1's play, Al's cell holds 47
  or 67, and every spider's 40. In Part 2's, a wraith's holds 40, but in room 20
  0, and the cells that a crawler is in and was in hold 33 and 32. In Part 3's,
  a worm's are 43 and 42, and a devil's 40.
- **Part 2's levers** are drawn as they lean at the time: a number only says how
  one starts. In room 3 two wraiths have moved theirs, and lit a burner, by the
  time the room has appeared.

## In Reluva

`Rooms` reads the file, and fails if the tables aren't these. `tileOf` has
the three parts' tables, and `drawRoom` draws a room as the file has it:
Part 1's room 17 lit, everything where it starts and nothing moving.

`reluva-tool paganitzu room` writes a room's picture, or a saved game's, and
prints its numbers; the data viewer's first page shows each room, and with N
the numbers over it.

## Sources and checks

- **Where the facts come from:** each part's routine that draws a cell,
  followed for every number from 0 to 129; the one that starts a room, at
  `0000:0555` in Part 1, `0000:0756` in Part 2 and `0000:046c` in Part 3;
  ModdingWiki's
  [level page](https://moddingwiki.shikadi.net/wiki/Paganitzu_Level_Format),
  by K1n9_Duk3, for the 16 x 12 numbers.
- **How it was checked:** all 66 rooms were started in the original, in
  DOSBox, and its screen compared with `reluva-tool`'s picture cell by
  cell. Of 12,672 cells, 11,869 were the same. Each of the others was
  looked into: scenery in its second picture, Al or a creature on the move,
  a gem or a statue's ball shining, a message over it, or room 17's dark.
  Six rooms were compared the same way in CGA.

## Open questions

None.
