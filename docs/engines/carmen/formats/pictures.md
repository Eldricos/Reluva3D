# Carmen Sandiego: pictures and palettes

> **Status:** partial · **Code:** `src/engines/carmen/formats/picture.cpp`, `src/engines/carmen/game_data.cpp` · **Checked on:** version 1.1, all 407 pictures · **Confidence:** confirmed unless marked

## Overview

Every picture is a resource of a [`.DAT` file](dat.md), with a header of
six bytes and one of five packings. Nine are shapes of one colour; the
rest are of 16. The same ones serve each of the game's five displays: a palette says what its 16 colours
become on CGA, Hercules, EGA or Tandy, and MCGA or VGA.

| File | Pictures |
|---|---|
| `CAR4.DAT` | 287 |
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

**The shapes**, at one bit a pixel, are `CAR4.DAT`'s 45 (the credits), 52
to 56 and 307 to 309. For VGA they're unpacked to 0 or 255 a pixel
(0857:a19f), so they have no colour of their own: the game gives them one. The names on
the Chronoskimmer's buttons, 307 to 309, are black *(confirmed)*.

### The packings

| Packing | What | Pictures |
|---|---|---|
| 0 | none | 12 |
| 1 | run-length, row by row | 13 |
| 2 | run-length, down columns of bytes | 16 |
| 3 | LZSS, row by row | 124 |
| 4 | LZSS, down columns of bytes | 242 |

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
| 0 | 2 | 0; in memory, a bit for each bank it was given |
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

`CAR4.DAT` has 36 sets. `BUBBLE.DAT`'s is the only one without a palette.

### Which palette a picture is in

*(from the code)*

| Pictures | Palette |
|---|---|
| A set's | the set's own; for `BUBBLE.DAT`'s, the [program's](program.md#the-palette) |
| A place's picture (+ 2) | the place's (+ 1) |
| The object of a place (+ 3) | one of the five in `CAR4.DAT`'s 6500, by the place's number (0166:166f) |
| The suspects, in `DOSSIERS.DAT` | the last of the six in `CAR4.DAT`'s 800 (02fb:00a0) |
| Acme's staff, `CAR4.DAT`'s 71 to 75 | the first five of 800, one each (07cf:0011, 0444:102e) *(confirmed)* |

## Behaviour

*(from the code)*

- **Loading:** a set is loaded at 0857:1d4a and let go at 0857:1ebe, a
  palette loaded at 0857:af08, and a picture unpacked at 0857:ab63.
- **Banks:** on VGA each palette takes 16 of the 256 colours, so sets on
  the screen together keep their own. A screen names the bank, from 1 to 8,
  or has the first that's free from 9 on (0857:a942, 0857:a995); the game
  stops with an error if there's none. The program's own palette has bank 0
  from the start (0857:252e) *(confirmed)*.
- **Colour 0** isn't moved into the palette's bank (0857:a285), so on
  screen it's always the first of VGA's 256: black, as it is in every
  palette of the game.
- **What's see-through** is up to how a picture is drawn, and the picture
  doesn't say: one routine leaves out the pixels of colour 0 (0857:191d,
  0857:3a26), another draws them (0857:5204), and a third draws a shape in
  one colour (0857:51fc).

## In Reluva

`readPicture` unpacks any of them to a byte a pixel, and refuses one that
isn't exactly its size. `GameData` lists every picture with the set it's
in, and gives its colours by the table above. Only the VGA colours are
read. In the data viewer, *B* leaves colour 0 out, and a shape is white.

## Sources and checks

- **Where the facts come from:** the pictures themselves, and the loader
  and the unpackers in `CARMEN.EXE` (0857:a670, 0857:9fce, 0857:a004,
  0857:a3e2, 0857:a495).
- **How it was checked:** `reluva-tool carmen check` unpacks all 407, each
  to its exact size with no bytes left over, and a prototype in Python,
  written apart from it, gives the same pixels and colours for every one.
  All were looked at, in the colours above, and are whole.

## Open questions

- What the two bytes a colour are for EGA and Tandy, and the byte for CGA
  and Hercules: needed only for those displays.
- Which pictures the game draws with colour 0 left out, and what colour it
  gives each shape: each with its screen.
