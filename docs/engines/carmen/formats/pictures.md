# Carmen Sandiego: pictures and palettes

> **Status:** partial · **Code:** none yet · **Checked on:** version 1.1, all 388 pictures · **Confidence:** confirmed unless marked

## Overview

Every picture is a resource of a [`.DAT` file](dat.md), with a header of
six bytes and one of five packings. All are of 16 colours. The same ones
serve each of the game's five displays: a palette says what its 16 colours
become on CGA, Hercules, EGA or Tandy, and MCGA or VGA.

| File | Pictures |
|---|---|
| `CAR4.DAT` | 268 |
| `COUNTRY.DAT` | 96 |
| `DOSSIERS.DAT` | 17 |
| `BUBBLE.DAT` | 7 |

## Layout

All numbers are little-endian but where said.

### A picture

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | height |
| 2 | 2 | width, in pixels |
| 4 | 2 | flags |
| 6 | | the packed pixels |

The flags *(from the code)*:

| Bits | What |
|---|---|
| 15 | set: bits 12 to 14 hold the bits a pixel, less one. Clear: one bit a pixel |
| 8 to 11 | the packing, 0 to 4 |
| 0 to 7 | 0 in every picture |

Unpacked, the rows follow each other from the top, each a whole number of
bytes. At four bits a pixel, the left pixel is in a byte's high bits.

### The packings

| Packing | What | Pictures |
|---|---|---|
| 0 | none | 9 |
| 1 | run-length, row by row | 12 |
| 2 | run-length, down columns of bytes | 11 |
| 3 | LZSS, row by row | 118 |
| 4 | LZSS, down columns of bytes | 238 |

Down columns, the first bytes are the first byte of each row from top to
bottom, then the second byte of each, and so on.

**Run-length:** a byte n under 128 is followed by n + 1 bytes to copy; any
other is followed by a byte to repeat 256 - n times. (PackBits, a common
code of the time, repeats once more.)

**LZSS:** a byte of eight flags, used from its lowest bit, says what each
of the next eight items is:

- 1: a byte to copy;
- 0: a big-endian `u16`, whose high 6 bits are a length, less 3, and low
  10 bits a place in the window to copy from.

The window is the last 1,024 bytes written, as a ring. It starts as zeros,
and the first byte goes to place 0x3be.

### A palette

99 bytes *(from the code)*:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | 0; in memory, the VGA colours it was given |
| 2 | 1 | how many colours: 16 |
| 3 | 48 | for VGA: red, green and blue for each, 0 to 63 |
| 51 | 16 | for CGA and Hercules: a byte for each colour |
| 67 | 32 | for EGA and Tandy: two bytes for each colour |

### A set of pictures

A resource of its own, then its pictures as the resources with the ids
that follow:

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | how many pictures |
| 1 | 1 | 0: a palette follows; else the set uses the one already loaded |
| 2 | 99 | the palette, if there is one |

`BUBBLE.DAT`'s set is the only one without a palette. The places' pictures,
the suspects' and the staff's aren't in sets.

## Behaviour

A set is loaded at 0857:1d4a and let go at 0857:1ebe *(from the code)*. On
VGA each set takes 16 of the 256 colours, the first bank that's free, so
sets on the screen together keep their own; the game stops with an error
if there's none. A picture is unpacked at 0857:ab63.

## In Reluva

Not read yet: phase 3 of the [plan](../PLAN.md). Only the VGA colours are
planned for.

## Sources and checks

- **Where the facts come from:** the pictures themselves, and the loader
  and the unpackers in `CARMEN.EXE` (0857:a670, 0857:9fce, 0857:a004,
  0857:a3e2, 0857:a495).
- **How it was checked:** a prototype unpacked all 388, each to its exact
  size with no bytes left over. The 48 places' pictures were looked at, in
  their VGA colours, and are whole.

## Open questions

- What the two bytes a colour are for EGA and Tandy, and the byte for CGA
  and Hercules: needed only for those displays.
- Which of a picture's colours is see-through, and how a picture says so.
