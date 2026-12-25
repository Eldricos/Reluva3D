# Test Drive: pictures (`*.PES`)

> **Status:** decoded · **Code:** `src/engines/testdrive/formats/pictures.cpp` · **Checked on:** 1.1's EGA disk, all 18 files · **Confidence:** confirmed unless marked

## Overview

Every picture in the game: 18 files, each a packed set of named shapes.

| File | What it holds |
|---|---|
| `ACCOLADE.PES`, `TESTDRV.PES` | The intro's publisher and title, and the car that drives in |
| `XROADA.PES` | The road's signs, cliffs, rocks and oil; the ticket, the dealership and *Game Over* |
| `XROADB.PES`, `XROADC.PES` | The other cars on the road, by size, and the police car |
| `GAS.PES` | The gas station, and its owners' signs |
| `SLOGO.PES`, `LLOGO.PES` | The five cars from behind, small and large, for the score table |
| `<car>.PES` | A car from inside: its dashboard, roof, wheel, gear lever, mirror and radar detector |
| `<car>SB.PES` | A car's page in the choice of cars, and its animation |

## Layout

### Packed

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `Pckd` |
| 4 | 4 | Size packed: the file's, less this header's 16 |
| 8 | 4 | Size unpacked |
| 12 | 2 | Method: 4 or 8, below |
| 14 | 2 | The unpacked bytes' [checksum](../../../common/arc.md#the-checksum) |
| 16 | | The packed bytes |

The methods are the ARC archiver's, by its numbers
([arc.md](../../../common/arc.md#the-format)): 4 for `TESTDRV.PES`, 8 for
the rest.

### Unpacked

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Size, all of it |
| 4 | 2 | How many shapes, *n* |
| 6 | 4*n* | Their names, four letters each; shorter ones end in spaces, or at a 0, whatever comes after it: the Corvette's digits do |
| 6 + 4*n* | 4*n* | Where each starts, from the end of this table |

### A shape

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Width in bytes, of 8 pixels each |
| 2 | 2 | Height |
| 4 | 2, 2 | Its hot spot, across and down, signed *(from the code)* |
| 8 | 2, 2 | Its place on the screen, across and down |
| 12 | 4 | What the screen's four colour planes get, below |
| 16 | | The stored planes, one after another: width × height bytes each, the leftmost pixel in the top bit |

The four bytes at 12 say two things, in their halves:

- **The low halves,** one byte after another: the bits are the screen's
  planes that a stored plane is drawn to. The first that's 0 ends the
  stored planes (`0x6ed3`).
- **The high half of the first byte** is planes that are 0 throughout, with
  nothing stored for them (`0x6f16`), **and of the second byte,** planes
  that are 1 throughout (`0x6f6a`), even if that byte's low half is 0. The
  other two bytes' are 0 in every file.

Between them, each of the screen's planes is named exactly once, in all 541
shapes *(confirmed)*. There are 23 ways in use, these among them:

| Bytes | Shapes | What |
|---|---|---|
| `01 02 04 08` | 117 | A full picture |
| `07 80 00 00` | 97 | One stored plane drawn to three, and the fourth 1: an outline |
| `2d 00 00 00` | 9 | One drawn to three, and the fourth 0 |
| `f0 00 00 00` | 11 | All 0: black, and nothing stored |

### Ways of drawing

| Way | From | What it does |
|---|---|---|
| Copy | `0x6d1c`, `0x6cbe` | What was there is gone |
| AND | `0x7c3b`, `0x7c63`, `0x8308` | Keeps what was there where the shape is 1 in every plane, colour 15 |
| OR | `0x7a37`, `0x7a5f`, `0x4df1` | Adds the shape's bits to what was there |
| XOR | `0x7e7c`, `0x8058` | Turns over the bits that the shape has: drawn twice, it's gone again |

A shape that moves over a picture comes with an outline: 15 all round, and
black where the shape goes. The outline is drawn by AND, then the shape
into it by OR, as the gear lever's knob is (`gnab`, then `gnob`: `0x3563`).
The road's outlines have names ending in `m` (`tk0m` for `trk0`). The
mirror (`mirr`) is one alone: its frame is colour 8, which the palette has
as black, and inside it is 15, through which its view shows *(confirmed)*.

### The palette

The screen is EGA's mode 0Dh, 320×200 in 16 colours (set at `0x4d96`). The
program gives it a palette of its own, 16 bytes at `DS:0xcc`: bits 0 to 2
are blue, green and red, and bit 4 makes them bright. 6 is brown, as on the
screens of the time. Colours 0 and 8 are both black.

## In Reluva

`readPictures` reads a file into shapes of colours 0 to 15, and refuses one
that doesn't match its checksum, or holds a shape larger than the screen.
Verify Game Files reads every one. The data viewer's first page shows each
shape at its place; `reluva-tool testdrive check` counts them, and
`reluva-tool testdrive export` writes them as PNGs. `Canvas`
(`src/engines/testdrive/game/canvas.cpp`) draws them in each of the ways
above; what the original gets wrong at the left edge, in all but copying,
is in [road-drawing.md](../systems/road-drawing.md#the-originals-own-mistakes).

## Sources and checks

- **Where the facts come from:** the files, the program's unpacking and
  drawing, and published descriptions of ARC's methods.
- **How it was checked:** all 18 files unpack to the size and the CRC they
  state. Drawn and compared with the original's screen in DOSBox: the
  Countach's roof, all 6,080 pixels the same; its dashboard, 28,429 of
  28,480, the rest being the needles and the shift light drawn over it;
  its page's `name`, with a plane that's 0, all 1,672; and its mirror's
  frame, all 447.
