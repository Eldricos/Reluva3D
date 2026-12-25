# Dark Forces: the menus' characters (`FONT`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/font.cpp` · **Checked on:** all 3, in `MENU.LFD` and `STANDARD.LFD` · **Confidence:** confirmed unless marked

## Overview

Characters in one colour, for the menus: `font8` in `MENU.LFD`, and `font6`
and another `font8` in `STANDARD.LFD` ([lfd.md](lfd.md)). The ones drawn over
the game are in [fnt.md](fnt.md).

## Layout

### Header

12 bytes.

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | The first character: 32, a blank |
| 2 | 2 | How many: 96 |
| 4 | 2 | Bits in a row of pixels: 8, or 16 |
| 6 | 2 | Height |
| 8 | 2 | The row the letters stand on *(inferred)* |
| 10 | 2 | 0 |

### Characters

A byte for each character's width, then each character's rows from the top
down, of 8 or 16 bits: the highest bit of the first byte is the leftmost
pixel, and a bit set is one that's drawn.

## In Reluva

`parseMenuFont` (`src/engines/jedi/formats/font.h`) reads one. The menus write
in `font8`, a pixel between letters ([menus.md](../systems/menus.md)). The data
viewer's *Fonts* page shows them, and
`reluva-tool jedi formats <install> font` reads them all.

## Sources and checks

- **Where the facts come from:** the files, and
  the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs), which have the
  second number as the last character: there are 96, up to 127.
- **How it was checked:** every file read to its end and looked at in the
  viewer; and `jedi.unit.pictures`, on a font made in the test: whole, cut
  short at each byte, and damaged.
