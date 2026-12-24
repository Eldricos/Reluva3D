# Star Trek: Starfleet Academy: the bridge films' masks (`.MRA`)

> **Status:** decoded · **Code:** `src/engines/stacademy/formats/masks.h` · **Checked on:** English 1.00, all 11 files · **Confidence:** confirmed unless marked

## Overview

The crew seen on the bridge are small films (`MOVIES` in `data.dat`,
`1STU.MVE`) laid over its picture. The file of the same name ending in
`.MRA` says for each pixel of each frame how much of the film shows.

## Layout

Big-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `MRA0` |
| 4 | 4 | The length of what follows this header |
| 8 | 4 | The longest frame's, its length's 4 bytes with it |
| 12 | 2 | Width |
| 14 | 2 | Height |

Then each frame: its length (u32), and runs, a word each, that end with
each row:

| Word | Run |
|---|---|
| 0x8000 + n | n pixels of what's behind |
| 0x4000 + n | n pixels of the film |
| n | n pixels of both: a byte each follows, up to 255 for the film alone, filled to an even number |

## In Reluva

`readMask`. The viewer's Films page shows such a film over plain blue, or
whole with M.

## Sources and checks

- **Where the facts come from:** the program's player (0x44a7b0) and its
  drawing of a frame (0x536ce0).
- **How it was checked:** every row of all 211 frames comes to its width,
  and every frame to its length. Each file has as many frames as its film,
  of the same size.
