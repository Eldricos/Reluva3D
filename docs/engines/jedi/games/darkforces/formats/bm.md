# Dark Forces: textures and pictures (`.bm`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/bitmap.cpp` · **Checked on:** all 911 in the copy at hand · **Confidence:** confirmed unless marked

## Overview

Pictures in a level's palette: walls, floors, skies, signs and switches in
`TEXTURES.GOB`, with the weapons and the status bar's parts, and 18 more in
`DARK.GOB`. A file holds one picture, or several, for a switch or an
animated texture.

## Layout

### Header

32 bytes.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `BM`, a blank and `0x1e` |
| 4 | 2 | Width |
| 6 | 2 | Height |
| 8 | 2 | The width again; -2 in a file of several pictures |
| 10 | 2 | The height again; how many pictures, in a file of several |
| 12 | 1 | Flags |
| 13 | 1 | The height's power of 2; 0 when it isn't one |
| 14 | 2 | How it's packed: 0 not at all, 1 or 2 ([Packed pictures](#packed-pictures)) |
| 16 | 4 | The size of the pixels, packed or not; 0 in seven files |
| 20 | 12 | 0 |

The flags seen are `0x36` for a solid picture and `0x3e` for one with holes,
`0x08` for the weapons and the status bar, and `0x06` and `0x00` in a few.
Bit `0x08` is the one for holes: colour 0 is then see-through. What the
other bits mean isn't known.

### Pixels

A byte each, by columns from the left, each column from the bottom up.

### Packed pictures

Five pictures are packed: `IWDTCHRT.BM` and `ZWMAZE4.BM` the first way,
`ZZDCHRTA.BM`, `ZZDCHRTB.BM` and `ZFSHGR.BM` the second. The columns come
after the header; after them, at 32 plus the pixels' size, a table of 4
bytes a column says where each starts, counted from the header's end.

A column is a row of codes, until it's as tall as the picture:

| Code | What follows | Means |
|---|---|---|
| 1 to 128 | As many bytes | Those pixels |
| 129 to 255, packed the first way | A byte | That pixel, the code less 128 times |
| 129 to 255, packed the second way | Nothing | See-through pixels, the code less 128 of them |

### Several pictures

18 files. The header's width is 1, and its height the size of all that
follows it. A picture of one pixel has a height of 1 too, which tells the
two apart.

| Offset | Size | Field |
|---|---|---|
| 32 | 1 | How many pictures a second; 0 for a switch |
| 33 | 1 | 2 |
| 34 | 4 each | Where each picture is, counted from offset 34 |

Each picture is a header of 28 bytes and its pixels, never packed:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Width |
| 2 | 2 | Height |
| 4 | 4 | Both again |
| 8 | 4 | The size of the pixels |
| 12 | 1 | The height's power of 2 |
| 13 | 11 | 0 |
| 24 | 1 | Flags, as the file's |
| 25 | 3 | 0 |

## Behaviour

On walls a texture repeats both ways, on floors and ceilings one of 64 by 64 does,
and signs are drawn once ([drawing.md](../systems/drawing.md#walls)). Colour 0 is
see-through only in signs, in what's drawn in an opening, and in a model's
`PLANE`.

A switch's two pictures are its two states, which the level's script
changes ([inf.md](inf.md)); any other file of several plays through its
pictures *(published)*. The rates seen are 2, 3, 9 and 14.

## In Reluva

- `parseBitmap` (`src/engines/jedi/formats/bitmap.h`) reads each kind into a
  `Bitmap` of one or more parts, and refuses one whose pixels or tables run
  past the end.
- The data viewer's *Textures* page shows each with all its pictures, and
  squares where it's see-through.
- `SceneRenderer` (`src/engines/jedi/world/renderer.h`) draws the levels with
  them, only the first picture of several.
- `reluva-tool jedi formats <install> bm` reads them all.

## Sources and checks

- **Where the facts come from:** the files, compared byte by byte, and
  the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs), which say no
  picture in the finished game is packed: the five are.
- **How it was checked:** every file read to its end and looked at by kind
  in the viewer; and `jedi.unit.pictures`, on pictures made in the test:
  whole, cut short at each byte, and damaged.

## Open questions

- What the flags' other bits mean, and the byte of 2 after the rate.
