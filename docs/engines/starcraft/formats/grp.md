# StarCraft: units' and icons' pictures (`.grp`)

> **Status:** decoded · **Code:** `src/engines/starcraft/formats/pictures.cpp` · **Checked on:** English 1.05 and a US CD, all 646 files · **Confidence:** confirmed unless marked

## Overview

A set of pictures that share a canvas: a unit from every side in every
pose, or a set of icons. 642 are in `StarDat.mpq`, three in the patch and
one on the CD. The pixels are indices into a palette the file doesn't name.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Frames |
| 2 | 2 | The canvas's width |
| 4 | 2 | The canvas's height |
| 6 | 8 each | The frames |

### A frame

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | x on the canvas |
| 1 | 1 | y on the canvas |
| 2 | 1 | Width |
| 3 | 1 | Height |
| 4 | 4 | Where its pixels are in the file |

Frames can share pixels.

### Pixels

First where each row starts, 2 bytes a row, counted from the frame's
pixels. Then the rows, in runs:

| Byte | Meaning |
|---|---|
| 0x80 and up | Its low 7 bits: that many pixels with nothing drawn |
| 0x40-0x7f | Its low 6 bits: that many of the next byte |
| 0x00-0x3f | That many pixels follow |

**Six files aren't packed:** `dlgs\terran.grp`, `dlgs\zerg.grp`,
`dlgs\protoss.grp`, `game\icons.grp`, `glue\chatroom\ichat.grp` and, on the
CD, `glue\create\icreate.grp` have a frame's pixels as they are, row by
row. Nothing in the file says so.

## In Reluva

`Grp` reads both sorts. It takes a file as not packed when its last frame,
read that way, ends exactly where the file does, which holds for those six
and no other. `reluva-tool starcraft picture` shows every frame, 17 to a
row, as units' come in 17 directions; the other 15 are these mirrored
*(inferred)*.

## Sources and checks

- **Where the facts come from:** comparing the files.
- **How it was checked:** each file's rows come to its frames' width, and
  its last run ends where the file does; some were looked at.
  `starcraft.unit.formats` (`grp`) reads both sorts, made in code.

## Open questions

- Which palette the game uses for each, and how it puts in a player's
  colours.
