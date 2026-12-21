# Wheel of Fortune 2003: sprites (UAP)

> **Status:** decoded · **Code:** `src/engines/artech/formats/uap.cpp` · **Checked on:** the English release's 7,084 UAP entries, in `wheel.dat` and `menus.dat` · **Confidence:** from the code unless marked

## Overview

Type 3 in the [data archives](dat.md): the game's sprites, drawn over
its 800 × 600 backgrounds. Each is an 8-bit picture with a palette of
its own, most of them partly see-through: the board's lit letter
tiles, the wheel's wedges, buttons, Vanna, the players. There are 7,084:
6,812 of kind 6, 190 of kind 4 and 82 of kind 5.

The program draws them from the entry as it is in the archive: its
drawing (0x44cab7 on) reads the fields below.

## Layout

### Header

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Width |
| 2 | 2 | Height |
| 4 | 2 | X: where its left edge goes on the 800 × 600 screen |
| 6 | 2 | Y: where its top goes. A sequence puts it where it says instead ([sequences.md](sequences.md#other-chunks)) |
| 8 | 4 | Kind: 4, 5 or 6, read as flags (0x44cb36) |
| 12 | 2 | Colours, index 0 among them |
| 14 | 2 | The first opaque index: those below it are blended by their alpha, those from it on copied. 0 in kind 5's; kind 4's are 1 but one *(seen, not traced)* |
| 16 | 8 × colours | The palette from index 0 (below) |

All three kinds are laid out so (0x44cad4: the palette at 16, the pixels
after it). In kinds 4 and 6, index 0's entry, bytes 16 to 23, is
magenta, 0xff00ff, with an alpha of 0, in every sprite *(seen, not traced)*: never
drawn, as index 0 is skipped (0x440dcf).

### Kinds

The kind's bits choose how the drawing goes (0x44cb3d): bit 1, set in
kind 6, gives the blending above; otherwise bit 0, set in kind 5, gives
one way and its absence, kind 4, another (0x44d945: three branches for
each screen depth). How kinds 4 and 5 differ from 6 in the drawing isn't
traced; their palettes say what they hold: kind 5's all opaque, kind
4's opaque but index 0 and one other *(seen, not traced)*.

One kind-4 sprite, `menus.dat`'s 436, 1004 × 77, is all index 0: the
last frame of a strip that a sequence, `seq\mapikcnt.tmp`, stretches
wider frame by frame until it is gone *(seen, not traced)*
([sequences.md](sequences.md#a-sequences-chunk)).

### Palette entries

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | Blue |
| 1 | 1 | Green |
| 2 | 1 | Red |
| 3 | 1 | 0 |
| 4 | 4 | Alpha, 0 (clear) to 255 (opaque); 0 in kind 5's |

The colour is stored already times its alpha: a blended pixel is drawn
as the colour plus the screen under it times (255 − alpha) / 255, a
channel at a time in the screen's own format (0x440e09, 0x43d632). In
every see-through colour of the archives, 653,962, no channel is above
the alpha *(seen, not traced)*.

Blue, green, red was chosen by drawing the sprites over the archives'
backgrounds: the other order turns the hibiscus blue and the letter
board's tiles orange, this one fits them *(inferred)*. The drawing in 24
bits writes the colour's three bytes in that order (0x440dfa), as a
Windows bitmap's are.

### Pixels

After the palette: a byte per pixel, a palette index, rows top to
bottom, each padded to a multiple of 4 bytes as a BMP's are. No pixel of
any sprite names a colour past its palette.

## In Reluva

`artech::decodeUap` decodes a sprite to an RGBA picture and its place on
the screen, the colours divided by their alpha again, so a picture
drawn with an ordinary alpha blend looks as the game's does. The data
viewer shows it over a checkerboard, with its kind and place; `reluva-tool artech dat-extract` writes it as a PNG.

## Sources and checks

- **Where the facts come from:** the program's drawing: its choice by
  kind (0x44cab7 to 0x44cc0e) and its blending drawers (0x43d490,
  0x440b00 on); the sprites themselves for the values seen; the colour
  order from drawing them over the backgrounds, which they fit.
- **How it was checked:** every sprite of the two archives decoded,
  each to its end; a sample drawn at its place over `wheel.dat`'s
  board and looked at; every palette's see-through colours checked
  against their alpha; `artech.unit.formats` on sprites built in the
  test.

## Open questions

- How the drawing of kinds 4 and 5 differs from kind 6's.
