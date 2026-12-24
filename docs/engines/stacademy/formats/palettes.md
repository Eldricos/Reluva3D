# Star Trek: Starfleet Academy: palettes (`.PAL`)

> **Status:** partial · **Code:** `src/engines/stacademy/formats/palettes.h` · **Checked on:** English 1.00, all 8 files · **Confidence:** published unless marked

## Overview

`PALETTES` in `data.dat`: the colours of the game's screens, with tables for
finding, lighting and blending them.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 768 | 256 colours: red, green and blue, 0 to 63. Some have a white of 255 |
| 0x300 | 32,768 | The nearest colour's index for each 15-bit colour, red highest *(confirmed)* |
| 0x8300 | 4 | `CWEN` |
| 0x8304 | 65,536 | For each colour, 256 lightnesses of it |
| 0x18304 | 65,536 | Two colours added |
| 0x28304 | 65,536 | Two colours multiplied |

## In Reluva

`readPalette` reads the colours alone; the tables follow from them. The
viewer's Pictures page shows them.

## Sources and checks

- **Where the facts come from:** the published
  [description](https://fodev.net/files/fo2/pal.html) of Fallout's, which
  the files have the length and mark of.
- **How it was checked:** in every file the indices at 0x300 are the nearest
  colours; the last two tables are the same whichever colour comes first,
  and come out lighter and darker.
