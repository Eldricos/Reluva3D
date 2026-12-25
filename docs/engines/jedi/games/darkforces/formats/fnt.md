# Dark Forces: the game's characters (`.fnt`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/font.cpp` · **Checked on:** all 7, in `DARK.GOB` · **Confidence:** confirmed unless marked

## Overview

The characters drawn over the game: the messages' two fonts (`GLOWING.FNT`,
`SWFONT1.FNT`, from `!` to `~`), and the digits of the ammunition, armour,
health and map (`AMONUM.FNT`, `SUPERWEP.FNT`, `ARMNUM.FNT`, `HELNUM.FNT`,
`MAP-NUMS.FNT`: `0` to `9`, and a sign after them). The menus' are another
kind, [font.md](font.md).

## Layout

### Header

32 bytes.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `FNT` and `0x15` |
| 4 | 1 | Height |
| 5 | 1 | How far apart the characters are: 1, or 0 in `GLOWING.FNT` *(from the code)* |
| 6 | 1 | How wide a blank is: 2 *(from the code)* |
| 7 | 1 | How far apart lines are: 2 *(from the code)* |
| 8 | 1 | The first character |
| 9 | 1 | The last |
| 10 | 22 | 0 |

### Characters

One after another, first to last: a byte for the width, then the pixels, a
byte each, by columns from the left, each from the bottom up. They're the
palette's colours, and 0 is see-through.

## In Reluva

`parseFont` (`src/engines/jedi/formats/font.h`) reads one. The data viewer's
*Fonts* page shows them, and `reluva-tool jedi formats <install> fnt` reads
them all.

## Sources and checks

- **Where the facts come from:** the files; `DARK.EXE`'s writing of messages
  (`0x4dc53`); and
  the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** every file read to its end and looked at in the
  viewer; and `jedi.unit.pictures`, on a font made in the test: whole, cut
  short at each byte, and damaged.
