# Director: cast members (`CASt` and their media)

> **Status:** partial · **Code:** none yet · **Checked on:** Battlegammon's 3,751 members (Director 6) · **Confidence:** confirmed unless marked

## Overview

Each member is a `CASt` chunk that says what it is, and most have media
in chunks of their own, found by `KEY*`
([movies.md](movies.md#key-what-belongs-to-what)). All numbers are
big-endian.

## Layout

### `CASt`

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | the kind |
| 4 | 4 | the common part's size |
| 8 | 4 | the kind's own part's size |
| 12 | | the common part, then the kind's own |

| Kind | What | Its own part | Media | How many |
|---|---|---|---|---|
| 1 | bitmap | 28 bytes, 22 if 1-bit | `BITD` | 3,577 |
| 2 | film loop | 14 | `SCVW` | 101 |
| 3 | field | 28 | `STXT` | 5 |
| 6 | sound | none | `sndH`, `sndS`, an empty `snd ` | 27 |
| 10 | digital video | 12 | none: a file outside | 7 |
| 11 | script | 2 | none ([scripts.md](scripts.md)) | 32 |
| 14 | transition | 6 | none | 2 |

Director has more kinds (palettes, shapes, buttons, rich text), which no
file read so far holds.

### The common part

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | the size of this header |
| 16 | 4 | the member's script, by its number in `Lctx`; 0 for none |
| the header's size | 2 | how many items |
| +2 | 4 each | where each item starts, and where the last ends |
| | | the items |

Item 1 is the member's name, after a length byte. For a digital video,
items 2 and 3 are the folder its author had it in and its file's name.

### Bitmaps

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | bytes in a row; the top bit is set unless the picture is 1-bit |
| 2 | 8 | top, left, bottom, right |
| 18 | 4 | the registration point: y, x, in the same space as the rectangle |
| 23 | 1 | bits a pixel: 8, 16 or 32 |
| 24 | 4 | the palette: a cast and a member, or -1 and one of Director's own, below 0 |

The sprite's place on the stage is where the registration point goes.

`BITD` holds the rows from the top down. If it is as long as the rows
together it is plain; if shorter, packed with PackBits. A byte `n` below
128 is followed by `n + 1` bytes as they are; from 129 up, by one byte to
be repeated `257 - n` times.

- **8-bit:** a palette index for each pixel.
- **16-bit:** each row is all its pixels' high bytes, then all their low
  ones. A pixel is five bits each of red, green and blue.
- **32-bit:** each row is four planes: one not used *(published)*, then
  red, green, blue.
- **1-bit:** the first pixel in a byte's top bit; a set bit is black
  *(inferred)*.

A member can be a bitmap of no size, with no `BITD`: eight are.

### Sounds

`sndS` holds the samples and nothing else: 16-bit ones big-endian, 8-bit
ones unsigned, the channels' in turn. They are not compressed: in all 27
sounds its size is what `sndH` gives.

`sndH`, 356 bytes, in 4-byte numbers:

| Offset | Field |
|---|---|
| 4 | bytes of samples |
| 36 | samples in each channel |
| 44 | samples a second: 11,025, 22,000, 22,050 or 44,100 |
| 48 | bytes a second |
| 68 | bits a sample: 8 or 16 |
| 72 | bytes a sample |
| 76 | channels |
| 80 | bytes for a sample of every channel |

### Fields

`STXT` has three 4-byte numbers: its header's size (12), the text's
length and the styles' length. The text follows, then its fonts, sizes
and colours by where they begin.

### Film loops

`SCVW` is a score in the same form as a movie's
([score.md](score.md)).

## In Reluva

Not read yet.

## Sources and checks

- **Where the facts come from:** Battlegammon's files. Tonguetwister's
  format notes ([movies.md](movies.md#sources-and-checks)) describe
  `CASt`, bitmaps and `BITD` the same way. The sounds' header was worked
  out from the 27 alone.
- **How it was checked:** all 3,569 `BITD` chunks unpack to just the size
  their rows need, the last byte read. The three boards, the menu and the
  setup screen drawn from them look right. The samples' form is the one
  of each pair in which neighbouring samples lie closer, in every sound.

## Open questions

- Director's own palettes: 3,573 bitmaps say -101 and one -100, and a
  score's first frame -102. Which is Windows' system palette isn't
  settled.
- A field's styles, and most of the kinds' own parts not described above.
