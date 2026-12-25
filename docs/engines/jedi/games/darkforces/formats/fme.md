# Dark Forces: still sprites (`.fme`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/sprite.cpp` · **Checked on:** all 59, in `SPRITES.GOB` · **Confidence:** confirmed unless marked

## Overview

One picture of a thing that looks the same from every side and doesn't
move: ammunition, lamps, debris. The levels' `FMES` name them
([o.md](o.md)). What moves or has sides is a [`.wax`](wax.md), built of the
same parts.

## Layout

### Frame

32 bytes, at the start of the file.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Where the picture's left edge is from the object's place, in its pixels |
| 4 | 4 | Where its top edge is, down from it: negative in every file, as it is above |
| 8 | 4 | 1 to draw it the other way round, left to right |
| 12 | 4 | Where its picture is in the file: 32 |
| 16 | 16 | 0 |

### Picture

A header of 24 bytes, then the pixels.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Width |
| 4 | 4 | Height |
| 8 | 4 | 1 if it's packed (23 of the 59) |
| 12 | 4 | The size of all the picture, packed; 0 if it isn't |
| 16 | 8 | 0 |

The pixels are a byte each, by columns from the left, each from the bottom
up. Colour 0 is see-through.

When it's packed, a table of 4 bytes a column comes first and says where
each column starts, counted from this header's start. The columns are
packed as a `.bm`'s the second way are
([bm.md](bm.md#packed-pictures)).

## Behaviour

It's drawn as a sprite of one frame, 10 of its pixels to a distance of 1
(`0x4bf14`, [drawing.md](../systems/drawing.md#sprites)).

## In Reluva

`parseStillSprite` (`src/engines/jedi/formats/sprite.h`) reads one. The data
viewer's *Sprites* page shows it, with a cross at the object's place, and
`toSceneSprite` (`src/engines/jedi/world/scene.h`) makes of it what's drawn.
`reluva-tool jedi formats <install> fme` reads them all.

## Sources and checks

- **Where the facts come from:** the files; `DARK.EXE` at the address given; and
  the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** every file read to its end and looked at in the
  viewer; and `jedi.unit.pictures`, on a plain and a packed one made in the
  test: whole, cut short at each byte, and damaged.
