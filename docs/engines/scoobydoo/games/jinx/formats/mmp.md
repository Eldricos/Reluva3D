# Scooby-Doo! Jinx at the Sphinx: pictures (`.MMP`)

> **Status:** decoded · **Code:** `src/engines/scoobydoo/formats/pictures.cpp` · **Checked on:** every picture in `HD.MMP` and `Mummy.MMP` drawn, and some compared by eye with the game's own frames (December 2026) · **Confidence:** from the code unless marked

## Overview

The game's pictures are in two MMFW resource files
([mmfw.md](mmfw.md)): `HD.MMP`, 1,613 pictures on the hard disk, and
`Mummy.MMP`, 2,091 on the CD. Each has the files' header, offsets, and
names and times, then the pictures' table below, then the pictures.

## Layout

### The table

Read at `0x413e70`. Each field is held for all *n* pictures at once, one
field after the other.

| Size | Field |
|---|---|
| 2 | 12, or the program refuses the file |
| *n* | A byte the game skips ([The first byte](#the-first-byte)) |
| *n* | The picture's flags ([The flags](#the-flags)) |
| 4 × *n* | The picture's size: its height, then its width, 2 bytes each (read at `0x42aec0`) |
| 4 × *n* | Its size unpacked, or 0 if it's stored unpacked: 1,501 of `HD.MMP`'s are packed, and 209 of `Mummy.MMP`'s |
| *n* | Where its colours come from ([The palette](#the-palette)) |
| 2 | How many shared palettes follow: 0 in both files |
| 1024 × that | The shared palettes, 256 colours each, read at `0x428710` |

### The first byte

The program reads it only when the file is opened with a flag that
keeps it (at `0x42e` in the file's object), and else skips it
(`0x413ed5`). The game opens its pictures without the flag (`0x421ec0`),
so in play it's never read. A writer at `0x414150` puts it back, for a
tool that saves the file, which the game doesn't use. No other code
reads it: unlike the other fields, it has no accessor.

Its values: 41 in 1,500 of `HD.MMP`'s pictures, 0 in 112 and 47 in 1;
1 in 920 of `Mummy.MMP`'s, 32 in 850, 9 in 193, 3 in 74, and 7, 0, 40,
15 or 44 in the other 54. They go with the pictures' uses: 41 is the
lips (`AhmedSzALips`), 32 the backgrounds and their masks, 40 and 44 the
credits, 0 the toolbar's items *(seen, not traced)*.

Taken as bits, it repeats what the picture's other fields say, and
bits 4, 6 and 7 are 0 in every picture *(confirmed)*:

- **Bit 3** is set in exactly the pictures stored packed: all 1,710.
- **Bit 0** is set only in pictures with their own palette: 2,713 of
  the 2,715. The two without it are `BKGD_Credits` (44) and
  `SIclickHeadWink_01` (0).
- **Bit 5** is set in all 2,035 pictures stored as runs, and in 329
  that aren't: the lips, the backgrounds and the Sign In screen's
  buttons among them.
- **Bits 1 and 2** are set in 100 and 27 pictures, mostly the places'
  hot spots (`_HS`), masks, the three scrolling backgrounds and the
  mini computer's large objects. Neither goes with a picture's size,
  its see-through pixels, or how many colours it has.

So it may be what the tool that made the file was asked to do with each
picture, with the flags what it did *(guessed)*.

### The flags

| Bits | What they mean |
|---|---|
| 0 | A palette at the start of the pixels: 1 at `0x413d40` |
| 2 and 3 | How the picture is clicked on: 0, 1 or 2 ([Clicking](#clicking)); 3 in none. Read at `0x413dc0` |
| 4 | Runs ([The pixels](#the-pixels)): read at `0x413e00` |

In `HD.MMP` the way of clicking is 2 in 1,610 pictures, 1 in 2 and 0 in
1; in `Mummy.MMP`, 2 in 1,579, 0 in 293 and 1 in 219. The other bits
are 0 in every picture.

### The palette

The table's last byte for a picture says where its colours come from
(`0x413d60` and `0x413d90`, used by the loader at `0x413550`):

| Value | Colours |
|---|---|
| 0 | None: its pixels are 4 bytes each |
| 1 | A palette of its own, at the start of its pixels |
| 2 or more | The shared palette numbered the value less 2, from after the table |

The byte is 1 in every picture with flag 1 set, else 0: 1,501 and 112
in `HD.MMP`, 1,214 and 877 in `Mummy.MMP`. No picture uses a shared
palette.

### The pixels

A packed picture is unpacked first, by the code at `0x42b560`: a stream
of literal bytes and copies of what has already come out, which ends
with a copy from no distance. What a code byte means depends on what came
before it:

| Code | When | What it does |
|---|---|---|
| 18 to 255 | The stream's first byte | Copies its value less 17 literal bytes |
| 0 to 15 | After a copy's trailing literals were none | Copies that many literals, plus 3; 0 is a longer run: 15, plus 255 for each 0 byte after it, plus the first byte that isn't |
| 0 to 15 | Just after a literal run | Copies 3 bytes from 2,049 back or more: by its bits 2 to 3 and the next byte's 8 |
| 0 to 15 | After a copy | Copies 2 bytes from up to 1,024 back: the same bits |
| 16 to 31 | Any time | Copies a length in its low 3 bits (0, longer, as above, from 7) plus 2, from 16,384 back or more by its bit 3 and the next two bytes' 14 bits; no distance at all ends the stream |
| 32 to 63 | Any time | Copies a length in its low 5 bits (0, longer, from 31) plus 2, from up to 16,384 back, by the next two bytes' 14 bits |
| 64 to 255 | Any time | Copies its bits 5 to 7 plus 1, from up to 2,048 back, by its bits 2 to 4 and the next byte's 8 |

After a copy, the low 2 bits of its last byte but one (the code
itself, or the first of its two distance bytes) are how many literal
bytes follow it, 0 to 3. The table's unpacked size is
the size this comes to, for every packed picture *(confirmed)*.

The pixels, packed or not, are then:

- **With a palette** (flag 1): 256 colours of 4 bytes first, and then
  each pixel is a byte, a colour's number. Without one, each pixel is its
  4 bytes.
- **A colour** is 4 bytes: how see-through it is, 0 opaque and 255 not
  there at all, then red, green and blue. The see-through ones soften
  the edges of the gang's outlines and shadows *(inferred)*.
- **With runs** (flag 16): 2*h*+1 two-byte offsets, from where they
  start: each row's runs, then each row's pixels, the runs' end being the
  pixels' start. A row's runs are bytes, pixels skipped and drawn by
  turns, starting with a skip and coming to the picture's width; the
  pixels drawn are taken in order. Pixels of 4 bytes start on a multiple
  of 4, so the last row's runs may end in a byte or more of padding,
  which is past the row's width.
- **Without runs**, each row is its pixels, padded to a multiple of 4
  bytes.

The gang, the things over a background and the toolbar mostly have
runs. Of the 47 backgrounds (`BKGD_`), 37 are whole rows of 4-byte
pixels stored unpacked, and 10 have a palette. All 3,704 pictures in the two files read this way, each row
coming to the picture's width and each row's pixels to its end
*(confirmed)*.

### Clicking

Whether a point is on the picture is asked at `0x412e70`, by way of
`0x412d60` from the sprites' test at `0x4250e2`. That test first takes a
point in the picture's rectangle only, turns it round if the sprite is
mirrored (across at `0x14` in the sprite, upside down at `0x15`), then
asks the picture how see-through it is there, 0 to 255, and counts the
click if that's no more than the sprite's own limit (at `0x18`):

- **0:** 0 everywhere, so the whole rectangle is the picture.
- **1:** with a palette, colour 0 is see-through (255) and every other
  colour solid (0); without one, the pixel's see-through byte.
- **2:** the see-through byte of the pixel's colour, or of the pixel.

With runs (`0x410720`), the pixels skipped count as see-through.

## In Reluva

- `src/engines/scoobydoo/formats/pictures.cpp` (`PictureFile`) reads the
  table, unpacks a picture and draws it as RGBA.
  `reluva-tool scoobydoo mmp-picture <file> <entry> <file.png>` writes
  one out, and `reluva-tool scoobydoo mmp-check <file>...` draws every
  picture and says which, if any, it couldn't. Reluva doesn't test
  clicks on pictures yet.

## Sources and checks

- **Where the facts come from:** `Scooby.exe`'s reader, its accessors and
  its loader, at the addresses given, read with `reluva-tool
  pe-disasm`; the two files compared with each other.
- **The unpacking** was found by running the program in the interpreter:
  the reads of a picture's bytes from `HD.MMP`, and the code run just
  after, led to `0x42b560`. What it does was read from its instructions,
  and written out in our own words above.
- **How it was checked:** every picture drawn by `mmp-check`, and some
  compared by eye with the game's own frames; `scoobydoo.unit.pictures`
  on bytes built in the test.

## Open questions

- What the first byte's bits 1, 2 and 5 were for, in the tools that
  made the files.
