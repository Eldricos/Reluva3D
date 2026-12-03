# Star Trek: Away Team: palettes and colour tables (`.pal`)

> **Status:** partial · **Code:** none yet · **Checked on:** the US English retail `DATA.dat`'s 6 `.pal` files (November 2026) · **Confidence:** inferred from their sizes and contents unless marked

## Overview

`DATA.dat`'s `Palettes/` holds a 256-colour palette and five tables for
drawing with it. The game's pictures are 16-bit
([frm16.md](frm16.md)), so these serve an 8-bit way of drawing: the
frame loader takes `.frm` files for an 8-bit screen
([frm16.md](frm16.md#behaviour)), though there are none in `DATA.dat`.
The game names the tables in its code (`Alpha20_80.pal` at `0x44ba3a`,
`FadeTable.pal` at `0x44ba91`).

The palette and its tables are loaded at every start, whatever the
screen's depth (`0x4f562d`, `0x4d5590`, `0x44b800`): each table read, or
if it won't read made from the palette and saved (`0x51daa0`,
`0x51e7d0`, `0x51dc40`), Alpha20_80 with a factor of 0.2, Alpha40_60 0.4
and BlackBias 0; a palette other than the one the tables were made from
has them deleted and made again (`0x44ba39`). Alpha20_80 and Alpha40_60
serve the 8-bit frames' drawing (`0x4b3552`) and others (`0x5388c7`,
`0x5645c2`); BlackBias is loaded, made and saved, and nothing else
reads it (`0x6da1b4`, only at `0x44bbca`-`0x44bbf2`). The screen's depth
is the settings' `Screen Bit Depth`, 16 unless set (`0x5f2776`), used as
the mode's set (`0x5578e0`); at 8 the frame loader wants `.frm` files
(`0x4b3ef7`), of which `DATA.dat` has none.

## Layout

| File | Size | What it holds |
|---|---|---|
| `GamePalette.pal` | 768 | 256 colours, 3 bytes each (red, green, blue, 0-255): its first 16 run from black to white; `GamePalette.bmp` beside it shows it |
| `Alpha20_80.pal`, `Alpha40_60.pal` | 65,536 | For two colours of the palette, the one nearest their blend, 20:80 and 40:60: 256 x 256 indices |
| `BlackBias.pal` | 65,536 | 256 x 256 indices, made with a factor of 0: each colour divided by its brightest channel (`0x51e527`); loaded and nothing else (below) |
| `FadeTable.pal` | 8,192 | Each colour faded: 32 levels x 256 indices |
| `InvColorTable.pal` | 32,768 | For each 15-bit colour, the palette's nearest: 2^15 indices |

## In Reluva

Not read yet.

## Sources and checks

- **Where the facts come from:** the six files' sizes and first bytes,
  and their names' strings in `Star Trek.exe`.
- **How it was checked:** not yet against the game's use of them.

## Open questions

- **Whether anything sets the screen to 8 bits:** the game's `Screen
  Bit Depth` setting can, but no installer or menu found writes 8 there.
