# Ultimate Yahtzee: run-length encoded artwork (`.RLE`)

> **Status:** decoded · **Code:** `src/engines/yahtzee/pages/rle.cpp` · **Checked on:** 95 files from the English, French and German CD editions · **Confidence:** confirmed

## Overview

The language folders contain title images, table backdrops and overlays.
The shared `TEXTURES` folder includes the animated high-score dice.
The images use 8-bit indexed color, RGB555, RGB565, or 24-bit color.

## Layout

All numbers are little endian.

| Header offset | Size | Field |
|---|---|---|
| `0x00` | 4 | Width in pixels |
| `0x04` | 4 | Height in pixels |
| `0x08` | 2 | Bits per pixel (8, 15, 16, or 24) |
| `0x0a` | 2 | Loop flag (0 or 1) |
| `0x0c` | 2 | Frame count when a full first frame is present |
| `0x0e` | 2 | Nonzero when the first record is a full frame |
| `0x10` | 1024 if 8-bit | 256 palette entries in B, G, R, unused byte order |

### Frame records

Each record starts with a 32-bit length including the length field.
Pixels are palette indices at 8 bits, little-endian RGB555 at 15 bits,
little-endian RGB565 at 16 bits, and BGR triples at 24 bits.

In a full frame, packets fill pixels in row order. A signed count byte
is followed by that many literal pixels when positive or one repeated
pixel when negative. A zero count byte introduces a signed 16-bit count
with the same rules.

A delta frame starts with the unsigned index of its first row. Pairs
of signed bytes give a pixel skip and a run count. Nonnegative skips are
relative to the current pixel. A negative skip moves to the next row at
column `-skip - 1`. A positive count repeats one pixel, a negative count
copies the corresponding number of literal pixels, and a zero count
consumes no pixel data. Skipped pixels keep their existing values.

## In Reluva

`reluva-viewer` previews full frames and applies deltas in file order.
The arrow buttons or Left and Right step through the resulting frames.
Overlay files on the sampled disc advertise two frames and contain one
delta record. The viewer displays that record as a single image with
transparent skipped pixels.

## Sources and checks

- **Where the facts come from:** file headers, palettes and record sizes
  on the supplied CD. The English executable reads the depth and initial
  frame flag at `0x405bf3` and `0x405c75`. Its full-frame readers at
  `0x406120`, `0x4061c0` and `0x406240` establish the wide counts. Its
  delta readers at `0x4062d0`, `0x4063c0` and `0x4064a0` establish the
  row skip and repeat rules. Frame advance at `0x405db0` uses the loop flag.
- **How it was checked:** decoded all 581 stored records across the 95
  CD files and compared title art and table backdrops with captures from
  the running game. The unit check covers wide counts, delta positioning,
  color conversion, standalone overlay transparency and truncated data.
