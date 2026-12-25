# Dark Forces: the cut scenes' pictures (`DELT`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/delta.cpp` · **Checked on:** all 121 in the copy at hand, and those in its 127 `ANIM` files · **Confidence:** confirmed unless marked

## Overview

A picture for a screen of 320 by 200, with its place on it: the cut scenes'
backgrounds and parts, the briefings' and the menus'. It's in the colours
of a `PLTT` of the same `.lfd` archive ([pltt.md](pltt.md),
[lfd.md](lfd.md)). Only the pixels it draws are in it, so the rest is
see-through.

## Layout

### Header

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Left edge on the screen |
| 2 | 2 | Top edge |
| 4 | 2 | Right edge, the last column in it |
| 6 | 2 | Bottom edge, the last row in it |

The edges may be wider than what's drawn: they are in one `DELT`, and 39
pictures of the `ANIM` files. A picture with nothing in it has its right
edge left of its left.

### Runs

Pieces of rows, until one whose first number is 0:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Twice the number of pixels, plus 1 if they're packed |
| 2 | 2 | The first pixel's column on the screen |
| 4 | 2 | Its row |
| 6 | | The pixels, a byte each, or packed |

Packed, they are codes of a byte, until there are as many pixels as the
run has. Half the code, without its lowest bit, is a count: with that bit
set, the next byte is a colour repeated so many times; without it, so many
bytes follow, a pixel each.

## In Reluva

- `parseDelta` (`src/engines/jedi/formats/delta.h`) reads one, and
  `Delta::draw` draws it over a screen.
- The cut scenes draw it moved, and turned over left to right, as their film
  says ([film.md](film.md)).
- The data viewer's *Screens* page shows each on the game's screen.
- `reluva-tool jedi formats <install> delt` reads them all.

## Sources and checks

- **Where the facts come from:** the files, and
  the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** every file read to its end, and some of the
  archives' looked at in the viewer; and `jedi.unit.pictures`, on a picture
  made in the test: whole, cut short at each byte, and damaged.
