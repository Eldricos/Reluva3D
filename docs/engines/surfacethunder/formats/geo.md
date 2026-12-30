# Battleship: Surface Thunder: mission grids (`.geo`)

> **Status:** partial · **Code:** `src/engines/surfacethunder/formats/map.cpp` · **Checked on:** the English 1.0 release's 32 `.geo` files in `Maps.mgf`, the missions' and `ClassicHW` and `ClassicSW` · **Confidence:** confirmed unless marked

## Overview

Each Arcade mission has a `.geo` file in `Maps.mgf`
([mgf.md](mgf.md)), named after it (`msn01-00.geo` for the second
mission, "All Ahead Full"), beside its `.gmb` map. It is the mission's
ground: a grid of 64 by 64 tiles, each naming one of the terrain's
models (deep, medium or shallow water, grass, trees, and the cliffs and
shores between them). It was decoded first to steer the run command's
ship ([running.md](../systems/running.md#arcades-second-mission)). The
loader is at 0x43ffc0.

## Layout

All numbers little-endian; offsets from the file's start. Every file
is 33,820 bytes: the loader reads the 0x41c bytes of the header, then
keeps as many as its first word says.

### The header

| Offset | Size | What |
|---|---|---|
| 0x00 | 4 | The file's size, 0x841c |
| 0x04 | 4 | 0xff5432dd, checked (0x440001) |
| 0x08 | 4 | 0 |
| 0x0c | 4 | 256, checked as 16 bits (0x44000b) |
| 0x10 | 2 | The grid's width, 64 |
| 0x12 | 2 | Its height, 64 |
| 0x14 | 24 | Six floats: 0, -3, -2, -1, 0, 1, in every file; the program never reads them (below) |
| 0x2c | 1004 | Zero |
| 0x418 | 4 | Where the tiles start, 0x41c: the loader reads width × height of them from there (0x440046) |

### The tiles

From 0x41c, 64 × 64 entries of 8 bytes, a row of 64 at a time: a
32-bit word, then a float, -3.0 in every tile of every file, which
the program never reads.

The word's low 12 bits are the tile's kind, an index into a table of
45 terrain models in the program (at 0x47cff0, entries of 0x124 bytes;
below), masked so at 0x43a3cf and 0x43bad8; no file uses more than the
low byte. Bits 12 and 13 are quarter turns and bit 14 mirrors the
tile: drawn, its model is turned by the turns × 90° and, when
mirrored, turned the other way and its x scaled by -1 (0x43bcc0 to
0x43bd4b). The height under a point (0x43a370) undoes the same: it
takes the point's place in its tile, flips x for a mirrored tile and
turns it back (0x43a461 to 0x43a4ab). A turn goes the way headings do
([gmb.md](gmb.md#the-records)): one turns the model's +x onto +z. No
other bit is set in these files.

Only the grid's size and its tiles' words are read: 0x43a2c0,
0x43a300, 0x43a370, 0x43a4e0, 0x43a6b0, 0x43b467 and the tile lookup
0x4400c0 are all that read it, and the loader keeps the grid at
0xb37758 as it is.

The grid is laid on the mission's ground with tiles 4 units wide: the
tile in column c and row r covers x from -128 + 4c and z down from
128 - 4r, so row 0 is the grid's +z edge: the program finds a
point's column as width / 2 + x / 4 (0x43a300) and its row as
height - 1 - (height / 2 + z / 4) (0x43a394), each rounded down. The
objects' places in the game's memory fall on water and shore tiles,
the ports on shores, and courses through water tiles steered the ship
clear.

### The terrain table

Each entry of the program's table starts with its model's name (260
bytes), which the program loads from `Objects.mgf` with the mission's
climate before it ([gmb.md](gmb.md#the-header)): `Tr-`, `Ar-` or
`Te-` (0x439ec0, "%s%s"), each of the 45 in three. It loads an entry
only when +0x110 is set, as all are, keeps the model at +0x11c and a
water model at +0x120 (`WL-Deep`, `WL-Medium` or `WL-Shallow`, by the
climate: 0x43a009), and clears +0x104. Its other words are never read:
at +0x108 a float (0.19 for the models with grass, 0.44 for those with
trees, 0 for water alone), at +0x10c a flag set for the models with
water, at +0x114 a water's kind (0 to 2 deep, medium and shallow, 3 to
11 the nine mixes between them) and at +0x118 the shape of its edge: 0
none, 1 a corner, 2 straight, 3 a diagonal, by the names
*(inferred)*.

The program's other uses of the table are by a tile's kind: the height
under a point (0x43a3da), the drawing (0x43baec), and 0x43a542 and
0x43b4e1. `ONWATER` ([scripts.md](../systems/scripts.md)) takes kinds
0 to 2, the plain waters, as water (0x43a6b0).

| Kinds | Models |
|---|---|
| 0 to 2 | `Deep`, `Medium`, `Shallow`: water |
| 3, 4 | `Grass`, `Trees`: land |
| 5 to 13 | Water between two depths: `Deep-Medium-Water-Diagonal-2` and on |
| 14 to 41 | Cliffs from water up to grass or trees: `Deep-Cliffs-Grass-Corner` and on |
| 42 to 44 | `Grass-Trees-Corner`, `-Diagonal`, `-Straight` |

## In Reluva

`parseGrid` (`src/engines/surfacethunder/formats/map.h`) reads a grid's
tiles: each one's kind, turn and mirror. The data viewer's *Maps* page draws it under its mission's map
([gmb.md](gmb.md)), each tile coloured by its kind.

## Sources and checks

- **Where the facts come from:** the program's loader at 0x43ffc0, and
  every piece of code that reads the grid or the terrain table; the
  files side by side (each the
  same size and header, the tiles filling the rest exactly); the
  terrain table's names and numbers, read from `Battleship2.exe`; and
  the second mission's objects, read from the game's memory as it ran,
  against the grid.
- **How it was checked:** a course planned over the second mission's
  water tiles steered the ship through the mission without running
  aground; every grid read and drawn under its map, the map's ships in
  its water; the game-files test's `readers` step; the unit test
  `surfacethunder.unit.map`.

## Open questions

- What the header's floats, the tiles' -3.0 and the terrain table's
  unread words were to the tool that wrote them: the program reads
  none of them.
