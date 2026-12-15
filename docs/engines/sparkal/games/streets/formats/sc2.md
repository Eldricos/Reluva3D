# Streets of SimCity: SimCity 2000's cities (`.sc2`)

> **Status:** partial · **Code:** `src/engines/sparkal/formats/sc2.cpp` · **Checked on:** the English 1.0 CD's 53 cities and `DEFAULT.SC2` · **Confidence:** layout confirmed; what the fields mean published unless marked

## Overview

The cities the game is driven through are SimCity 2000's own city files:
53 in `cities\` on the CD (also copied by the installer), and
`DEFAULT.SC2` beside the program, the one SCURK starts from. Its
importer reads a player's own SimCity 2000 cities too (its file dialog
offers "SimCity 2000 Files (*.sc2)"). A city is 128 by 128 tiles; each
grid of what's on them is a chunk of the file.

## Layout

All numbers are big-endian. A file is a 12-byte header and the chunks
after it, each an 8-byte header and its bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `FORM` |
| 4 | 4 | The file's length, less these 8 bytes |
| 8 | 4 | `SCDH` |
| 12 | | The chunks, to the end of the file |

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | The chunk's id: `CNAM`, `MISC`, `ALTM`... |
| 4 | 4 | Its length as stored |
| 8 | | Its bytes |

### Packing

Every chunk but `CNAM` and `ALTM` is packed in runs. A byte of 1 to 127
is followed by that many bytes as they are; one of 129 to 255, by one
byte to repeat that many times, less 127. A run of 0 or 128 is in none of
the CD's files.

### The chunks

Every city on the CD has the same 21 chunks, in this order, each of the
same size once unpacked:

| Chunk | Unpacked | What |
|---|---|---|
| `CNAM` | 32 | The city's name: a byte of its length (31 in every file on the CD), the name, then 0s; the name ends at its first 0 *(confirmed)* |
| `MISC` | 4,800 | 1,200 32-bit numbers: among them the city's founding year (3), its money (5), and how many tiles of each `XBLD` value it has (124 to 379) |
| `ALTM` | 32,768 | A 16-bit word a tile: bits 0 to 4 the ground's height, 0 to 31 (in 100s of feet, from 50) |
| `XTER` | 16,384 | A byte a tile: the ground's slope, and water ([its codes](#xter-the-ground-and-water)) |
| `XBLD` | 16,384 | A byte a tile: what's built on it (roads, rails, buildings...) |
| `XZON` | 16,384 | A byte a tile: bits 0 to 3 its zone, 0 to 9 ([the zones](#xzon-the-zones)); bits 4 to 7 a building's corners |
| `XUND` | 16,384 | A byte a tile: what's under it, subways and pipes |
| `XTXT` | 16,384 | A byte a tile: the sign on it, as the number of its label: 1 to 50 the player's signs, 51 to 200 the city's services and buildings, 250 to 255 its neighbours and sports teams |
| `XLAB` | 6,400 | 256 labels of 25 bytes: a byte of its length, then up to 24 characters; label 0 the mayor's name, the others by `XTXT`'s numbers. The layout is confirmed on every file |
| `XMIC` | 1,200 | 150 records of 8 bytes, one for each of the city's services and buildings with a label, its first byte the tile it's for |
| `XTHG` | 480 | Not known |
| `XBIT` | 16,384 | A byte a tile of flags, each a guess in the write-up: powered, watered and the like |
| `XTRF`, `XPLT`, `XVAL`, `XCRM` | 4,096 each | Maps of traffic, pollution, land value and crime: 64 by 64, a byte for each 2 by 2 tiles *(inferred)* |
| `XPLC`, `XFIR`, `XPOP`, `XROG` | 1,024 each | Maps of police, fire cover, population and growth: 32 by 32, a byte for each 4 by 4 tiles *(inferred)* |
| `XGRP` | 3,328 | Not known |

The grids are in one order: tile *n* of each is the same place, as a
map of the grids shows (roads cross water on bridges, buildings stand
only on land). Which way the game turns them in its world isn't known
yet.

### XTER: the ground and water

| Codes | What |
|---|---|
| `00` to `0D` | Dry land, of 14 slopes |
| `10` to `1D` | The same slopes, under water |
| `20` to `2D` | The same, under water just short of a height of 1 |
| `30` to `3D` | The same, with water on the surface |
| `3E` | A waterfall |
| `40` to `45` | Water on the surface: canals (`40`, `41`) and bays (`42` to `45`) |

Every tile of every city on the CD has one of these codes.

### XZON: the zones

| Code | Zone |
|---|---|
| 0 | None |
| 1, 2 | Light and dense residential |
| 3, 4 | Light and dense commercial |
| 5, 6 | Light and dense industrial |
| 7 | A military base |
| 8 | An airport |
| 9 | A seaport |

No tile on the CD has a zone of 10 to 15.

### Values seen

- **The ground's height** in the CD's cities runs from 0 to 29, most at
  4. Under water it's lower than the lowest dry land in nearly every
  city, as a height should be.
- **`ALTM`'s other bits** are set too: bits 5 to 13, bit 7 most often.
  Bit 7 doesn't follow water: of the CD's tiles it's set on 66,990 of
  dry land and clear on 27,352 under water, so it isn't the water flag
  the write-up guesses at.
- **`XTXT`'s numbers** all have a label in `XLAB` but 201 to 221,
  which the write-up's ranges leave out and 12 of the CD's cities have
  on some tiles, without labels: what they mark isn't known.
- **Signs for the game:** 19 of the CD's cities have a player's sign
  (a label from 1 to 50) "streets start" (or "Streets Start"), and one
  each "Sunday Driver" and "Final": signs put in for Streets of SimCity
  *(inferred)*. The program holds no
  such text, so how, or whether, it reads them isn't known.

## In Reluva

`Sc2City` (`src/engines/sparkal/formats/sc2.cpp`) reads a city: every
chunk unpacked, those above checked to be their size; the name, the
labels, and each tile's height, `XTER`, `XBLD` and `XZON` bytes, and
whether water covers it. A chunk it doesn't know is kept as it's stored.

- **The data viewer** draws each city from above, a square a tile: the
  ground by its height and water, then (L) what's built, each `XBLD`
  value its own colour, or the zones; the tile under the mouse is said
  in full below the map.
- **`reluva-tool sparkal city <file.sc2>`** gives a city's chunks,
  heights, water and labels; given a folder, every city in it, and
  whether each reads.

## Sources and checks

- **Where the facts come from:** the layout, the packing and each
  chunk's size from the CD's 54 files, read with a script and compared;
  what the chunks mean from David Moews's "SimCity 2000 File Format
  (MS-DOS Version)", 9 December 1995
  ([djm.cc](https://www.djm.cc/simcity-2000-info.txt)), not checked
  against the game but for the codes and values the CD's files hold (the
  labels' numbers: label 52, "SimBus System", is on the tiles whose
  `XTXT` is 52, as the write-up has it); the
  importer's file filter from `Streets.exe`'s strings.
- **How it was checked:** every city on the CD read by `reluva-tool
  sparkal city`, and drawn by the viewer; `sparkal.unit.sc2` reads a
  city built in the test, unpacks runs of each kind, and refuses damaged
  ones (a wrong header or length, a chunk cut short or of the wrong
  size, a run of 0, a needed chunk missing).

## Open questions

- Which way the game lays the tiles out in its world, and what it takes
  from each chunk.
- `ALTM`'s bits 5 to 15, and whether the game reads them.
- Whether the game reads the "streets start" signs.
- What `XTXT`'s 201 to 221 mark.
