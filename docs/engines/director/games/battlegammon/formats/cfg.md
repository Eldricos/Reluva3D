# Battlegammon: the pieces' places (`.cfg`)

> **Status:** decoded · **Code:** `src/engines/director/battlegammon/places.cpp` · **Checked on:** all 12 files of the English release · **Confidence:** confirmed unless marked

## Overview

Where each piece stands on the stage, by its point and its place in the
pile there. There is a file for each board, view and home zone. The
library reads them (`Notify.x32`, 0x100063d2) and tells the scripts where
to put each piece.

## Layout

### The names

`<view>[r]<board>.cfg` (0x1000681e):

| Part | |
|---|---|
| `2d`, `3d` | the view |
| `r` | the home zone on the left |
| `Canyon`, `Desert`, `Gothic` | the board; `Desert` is the spaceship |

### The lines

Text, 28 lines, each a name and 15 places in pixels from the stage's top
left:

```text
Line1  : p1(<x>,<y>), p2(<x>,<y>), ... p15(<x>,<y>);
```

| Name | Where |
|---|---|
| `Line1` to `Line24` | the points |
| `hBlack`, `hWhite` | the pieces borne off |
| `bBlack`, `bWhite` | the bar |

`p1` is the first piece of a pile, at the board's edge. In the 2-D files
the sixth starts a second layer over the first.

Every file is 5,908 bytes, each number padded with spaces to three
places.

## In Reluva

`readPlaces` reads a file whole, all 28 lines of 15, or refuses it; Verify
Game Files uses it too. A place is taken as the piece's registration point
*(inferred)*: the pieces then stand on the points of all 12 pictures of
the boards.

## Sources and checks

- **Where the facts come from:** the 12 files, and the library at the
  addresses given.
- **How it was checked:** all 12 read: 28 lines of 15 places in each, x
  from 20 to 620 and y from 31 to 457, all on the 640 x 480 stage.

## Open questions

- Whether a place is the piece's registration point to the pixel.
