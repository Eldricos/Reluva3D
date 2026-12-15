# Wheel of Fortune 2003: sprites (UAP)

> **Status:** decoded · **Code:** `src/engines/artech/formats/uap.cpp` · **Checked on:** the English release's 7,084 UAP entries, in `wheel.dat` and `menus.dat` · **Confidence:** inferred unless marked

## Overview

Type 3 in the [data archives](dat.md): the game's sprites, drawn over
its 800 × 600 backgrounds. Each is an 8-bit picture with a palette of
its own, most of them partly see-through: the board's lit letter
tiles, the wheel's wedges, buttons, Vanna, the players. There are 7,084:
6,812 of kind 6, 190 of kind 4 and 82 of kind 5.

Worked out from the files, not yet from the program's code: the fields
are known by what they do to the picture.

## Layout

### Header

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Width |
| 2 | 2 | Height |
| 4 | 2 | X: where its left edge goes on the 800 × 600 screen |
| 6 | 2 | Y: where its top goes |
| 8 | 4 | Kind: 4, 5 or 6 |

### Kinds 4 and 6

| Offset | Size | Field |
|---|---|---|
| 12 | 2 | Colours, counting index 0, which isn't stored |
| 14 | 2 | Every colour with an alpha below 255 has an index below this; kind 4's are 1 but one |
| 16 | 2 | 255 in every sprite |
| 18 | 2 | 255 in every sprite |
| 20 | 4 | 0 in every sprite |
| 24 | 8 × (colours − 1) | The palette from index 1 (below) |

Index 0 is clear.

### Kind 5

| Offset | Size | Field |
|---|---|---|
| 12 | 4 | Colours |
| 16 | 8 × colours | The palette from index 0, every alpha 255: opaque |

### Palette entries

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | Blue |
| 1 | 1 | Green |
| 2 | 1 | Red |
| 3 | 1 | 0 |
| 4 | 4 | Alpha, 0 (clear) to 255 (opaque); 0 in kind 5's |

Blue, green, red was chosen by drawing the sprites over the archives'
backgrounds: the other order turns the hibiscus blue and the letter
board's tiles orange, this one fits them.

### Pixels

After the palette: a byte per pixel, a palette index, rows top to
bottom, each padded to a multiple of 4 bytes as a BMP's are. No pixel of
any sprite names a colour past its palette.

## In Reluva

`artech::decodeUap` decodes a sprite to an RGBA picture and its place on
the screen. The data viewer shows it over a checkerboard, with its kind
and place; `reluva-tool artech dat-extract` writes it as a PNG.

## Sources and checks

- **Where the facts come from:** the sprites themselves; the colour
  order from drawing them over the backgrounds, which they fit.
- **How it was checked:** every sprite of the two archives decoded,
  each to its end; a sample drawn at its place over `wheel.dat`'s
  board and looked at; `artech.unit.formats` on sprites built in the
  test.

## Open questions

- What sets kinds 4, 5 and 6 apart for the game, beyond the palette.
- The fields at 14 to 23: the second is always 255 and 255, the last 0.
- One kind-4 sprite, 1004 × 77, is all index 0: what it's for.
- The program's code that draws them, to confirm the colour order and
  how alpha is blended in 16-bit colour.
