# Game++: a landscape's maps (`.hmp`, `.gmp`, `.vmp`, `.foc`)

> **Status:** decoded · **Code:** `src/engines/gamepp/formats/maps.cpp` · **Checked on:** US retail 1.0, all 152 maps · **Confidence:** confirmed unless marked

## Overview

A mission's ground is drawn as a model ([rto.md](rto.md)). Beside it are
maps the game plays on: its heights (`.hmp`, 41), which way it slopes
(`.gmp`, 36), what's seen from where (`.vmp`, 40) and where units can go
(`.foc`, 35).

## Layout

All numbers are little-endian. Cells go along x, row after row along z.

### Heights and grades

| Size | Field |
|---|---|
| 4, 4 | Points along x and z: 256 each |
| 4 | Bytes a point: 2 for heights, 4 for grades |
| 12, 12 | The least and greatest x, y, z, as floats |
| | The points |

A height is 0 at the least y and 65536 would be the greatest (0x6a73b0).
One of 0 is a hole, which takes the height of the point beside it
(0x6a8260). A
grade is two 2-byte numbers *(inferred)*:

| Field | |
|---|---|
| Up | How much of the ground's normal points up: 16384 on the level; signed, and below 0 in 47 cells of one map |
| Downhill | The way down, in 65536ths of a turn from −z towards +x |

### What's seen

| Size | Field |
|---|---|
| 4 | Version, 0 or 1 |
| 4 | Blocks, 1 or 2 |
| 4, 4 | Cells along x and z: 65 each, or 64 |
| 8, 8 | The least and greatest x, z, as floats |
| 2 each | Each cell's block |
| 2 each | Where in the block its view starts |
| | The blocks: in version 1 each has its length (2) first; in version 0, two of the maps, a block ends with its last view |

A view is a square of cells round the one it's from, 9 or 15 across (15
where there are 64 cells), by rows. Cells with the same view share it. It
is a run of bytes:

| Byte | |
|---|---|
| `0x80` to `0xff` | As many cells as the low 5 bits say are seen; bit 5 ends the row |
| `0x40` to `0x7f` | As many rows as the low 6 bits say have nothing seen |
| `0x00` to `0x3f` | That many cells aren't seen |

### Where units can go

| Size | Field |
|---|---|
| 4 | 0 |
| 4 | N, the number of regions |
| 16 | The least x and z, the greatest x and z, as floats |
| 192 × 192 × 2 | The cells: their region in the high 12 bits, its kind in the low 4 |
| N × 10 | The regions: the column and row of the cell in the middle, how many cells wide and deep (7 at most), kind; 2 bytes each |

A cell is 10 units square, counted from the least x and z, so most
landscapes, 1,640 units across, fill 164 of the 192. The first region is
the edges and what's left over.

| Kind | Cells | Slope there | What it looks to be |
|---|---|---|---|
| 0 | 24,381 | 30° | The edges: nowhere *(inferred)* |
| 1 | 210,601 | 19° | Hills *(inferred)* |
| 2 | 531,299 | 6° | Open ground *(inferred)* |
| 3 | 2,393 | 17° | |
| 5 | 646 | 3° | |
| 6 | 140,077 | 22° | |
| 7 | 168 | 2° | |
| 8 | 1,895 | 3° | |
| 9 | 216 | 0° | |

## In Reluva

`readHeightMap`, `readGradeMap`, `readVisibleMap` and `readPassabilityMap`
read them, and refuse one that doesn't fit together. The data viewer
shows them over the heights ([data-viewer.md](../systems/data-viewer.md)).

## Sources and checks

- **Where the facts come from:** the files, compared with each other. The
  program's readers haven't been traced.
- **How it was checked:**
  - all 152 are read to their last byte; every view is as many rows as
    the others and ends where the next starts, and every cell's kind is
    its region's;
  - a grade's first number goes with the cosine of the heights' slope on
    all 36 maps (a correlation of 0.8 to 0.94, but 0.62 on one), and its
    second with the way down, within 2° on average; laid the other way
    round it doesn't;
  - what's hidden in a view is lower or behind: on 35 of the
    37 maps of version 1 the cells seen go with low ground (−0.58 to
    −0.83), and on none when the views are laid the other way;
  - the kinds of region go best with the slopes on 31 of 35 landscapes
    when a cell is 10 units and rows go along z, of eight ways tried. On
    the other four they hardly go with them in any.

  `gamepp.gamedata.contents` keeps the counts, and `gamepp.unit.maps`
  tries made-up maps, whole and damaged.
- **Confidence:** confirmed for the layout; what the numbers mean is
  inferred, from how well they fit.

## Open questions

- What kinds 3 and 5 to 9 are, and which units each lets through.
- Whether a view is of the ground, or of units standing on it.
