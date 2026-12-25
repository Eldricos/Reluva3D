# Test Drive: pictures (`*.PES`)

> **Status:** partial · **Code:** `src/engines/testdrive/game_files.cpp` (the header only) · **Checked on:** 1.1's EGA disk, all 18 files · **Confidence:** confirmed unless marked

## Overview

Every picture in the game: 18 files, each a packed set of named shapes.

| File | What it holds |
|---|---|
| `ACCOLADE.PES`, `TESTDRV.PES` | The intro's publisher and title, and the car that drives in |
| `XROADA.PES` | The road's signs, cliffs, rocks and oil; the ticket, the dealership and *Game Over* |
| `XROADB.PES`, `XROADC.PES` | The other cars on the road, by size, and the police car |
| `GAS.PES` | The gas station, and its owners' signs |
| `SLOGO.PES`, `LLOGO.PES` | The five cars from behind, small and large |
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
| 14 | 2 | CRC-16 of the unpacked bytes: polynomial `0xa001`, starting from 0 |
| 16 | | The packed bytes |

The methods are the ARC archiver's, by its numbers:

- **4, squeezed** (`TESTDRV.PES` alone): Huffman codes, their tree first: a
  16-bit count of nodes, then two 16-bit children each. A child below 0
  stands for the byte -(child + 1), 256 being the end. Codes are read from
  each byte's lowest bit up.
- **8, crunched** (the rest): LZW. The first byte is the longest code, 12
  bits; codes start at 9, 256 clears the table, and at each clear or
  lengthening the rest of the group of 8 codes is skipped.

What comes out of either is run-length coded: `0x90` and a count repeat the
byte before to that many in all, and `0x90` 0 is a `0x90` itself.

### Unpacked

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Size, all of it |
| 4 | 2 | How many shapes, *n* |
| 6 | 4*n* | Their names, four letters each |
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

Each of the four bytes at 12 is for one stored plane, and 0 ends them.
The low half's bits are the screen's planes that the stored plane is drawn
to; the high half's are planes cleared, with nothing stored for them. A
byte with an empty low half stores no plane. Across a shape's bytes, each
of the screen's planes is named exactly once, in every shape there is.
`01 02 04 08` is a full picture; `2d` is one stored plane drawn to three,
with the other cleared.

Many shapes for the road come with an outline, its name ending in `m`
(`tk0m` for `trk0`), to cut the shape out of what's behind it
*(inferred)*.

### The palette

The screen is EGA's mode 0Dh, 320×200 in 16 colours (set at `0x4d96`). The
program gives it a palette of its own, 16 bytes at `DS:0xcc`: bits 0 to 2
are blue, green and red, and bit 4 makes them bright. 6 is brown, as on the
screens of the time.

## In Reluva

Nothing draws them yet. Verify Game Files checks each file's name and
size against its header.

## Sources and checks

- **Where the facts come from:** the files, the program's unpacking and
  drawing, and published descriptions of ARC's methods.
- **How it was checked:** all 18 files unpack to the size and the CRC they
  state. Drawn and compared with the original's screen in DOSBox: the
  Countach's roof, all 6,080 pixels the same; its dashboard, 28,429 of
  28,480, the rest being the needles and the shift light drawn over it;
  its page's `name`, with a cleared plane, all 1,672.

## Open questions

- The mirror (`mirr`) isn't on the original's screen as it's stored: what
  is drawn over it, or how, isn't known.
