# Director: cast members (`CASt` and their media)

> **Status:** partial · **Code:** `src/engines/director/formats/cast.cpp`, and a file for each kind · **Checked on:** Battlegammon's 3,751 members (Director 6) · **Confidence:** confirmed unless marked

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
be repeated `257 - n` times. 128 itself is never used.

- **8-bit:** a palette index for each pixel. White is 0 and black 255
  ([palettes.md](palettes.md)).
- **16-bit:** two bytes a pixel, the top bit 0, then five bits each of
  red, green and blue.
- **32-bit:** four bytes a pixel: 0, red, green, blue. The first isn't
  how solid the pixel is: it is 0 throughout.
- **1-bit:** the first pixel in a byte's top bit; a set bit is black
  *(inferred)*. The three there are make a mouse cursor, two dice, and its
  mask, which is set where the cursor covers what is under it.

**In a packed picture of 16 or 32 bits the pixels' bytes are taken
apart:** a row has the first byte of each of its pixels, then the second
of each, and so on. In a plain one each pixel's bytes are together. 31 of
the 16-bit pictures and two of the 32-bit ones are plain, none of more
than 272 pixels.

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

### Digital videos

A film is a file outside, by the name in the common part. The member's
own 12 bytes are the same in six of the seven,
`0000 0000 00f0 0140 0a00 402a`; the opening film's has `400a` at the
end. Bytes 4 to 7 are the film's height and width. The rest isn't known.

### Transitions

The member's own part, 6 bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | 0 |
| 1 | 1 | how coarse it is: 1 and 4 |
| 2 | 1 | the kind, as Lingo numbers them *(published)*: 26 in both |
| 3 | 1 | 2: not known |
| 4 | 2 | how long it takes, in milliseconds: 1250 and 200 |

What 26 looks like is in [stage.md](../systems/stage.md#transitions).

### Fields

The member's own part, big-endian as all of it:

| Offset | Size | Field |
|---|---|---|
| 3 | 1 | how it keeps its size: 3 in all five, as high as its box whatever the text *(inferred)* |
| 6 | 2 each | the background's red, green, blue *(inferred)*: white |
| 14 | 2 each | its box: top, left, bottom, right |
| 26 | 2 | the height of a line |

Battlegammon's names and scores have boxes 14 high and its message one of
13, lower than their lines of 16. A recording shows their text cut off
there *(confirmed)*.

`STXT` has three 4-byte numbers: its header's size (12), the text's
length and the styles' length. The text follows, then its styles: a
2-byte count, and for each the 20 bytes that the Macintosh's text editor
keeps for one ("scrap" styles, *(published)* in Inside Macintosh):

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | the first character it is for |
| 4 | 2 | the line's height |
| 6 | 2 | its ascent |
| 8 | 2 | the font, by its number in `Fmap` |
| 10 | 1 | 1 bold, 2 italic, 4 underlined, together |
| 12 | 2 | the size |
| 14 | 2 each | red, green, blue |

### `Fmap`: the fonts' names

One for the whole file.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | the size of the list, to where the names start less 8 |
| 4 | 4 | the size of the names |
| 16 | 4 | how many fonts |
| 36 | 8 each | where its name is among the names (4), the system it is of (2) *(inferred)*, its number (2) |

A name is a 4-byte length and its text.

### Film loops

`SCVW` is a score in the same form as a movie's
([score.md](score.md)). The member's own part begins with the space its
pictures take: top, left, bottom, right, 2 bytes each, by their places on
the stage.

Its sprites name their cast as -1, the one the loop is in. In 26 of the
101 it is 0 or 1 instead, a place in the loop's cast's own list of casts
(0x45b7fc, 0x4132f6).

That list is the chunk `ccl `: a 4-byte size of its header, 4, then a list
of pieces, a path each, after 2 bytes that are 0. A path is a length of 1
byte and its text. In `dCRY.cxt` 0 is `dFUT` and 1 is `Victory`; in the
other casts that have it 0 is `Victory`. A cast is found by the name in
its path, as those a movie links are. The movie's score and its scripts
don't use the list.

### Scripts

The member's own part is 2 bytes: 1 for a script of the score's, a
behaviour, and 3 for a movie script. The script itself is found by the
number in the common part ([scripts.md](scripts.md)).

## In Reluva

In `src/engines/director/formats/`:

| File | What it reads |
|---|---|
| `cast.cpp` | the members of a file (`Cast`), and what belongs to each |
| `bitmap.cpp` | `BITD`. 1 and 8 bits stay numbers of a palette's colours, 16 and 32 become full colour. Five bits become eight with the top three repeated below them *(guessed)* |
| `sound.cpp` | `sndH` and `sndS`, to 16 bits |
| `field.cpp` | `STXT` and `Fmap` |
| `score.cpp` | film loops |
| `transition.cpp` | transitions |

A damaged member is an error, never half read. A form that no file read
so far has, as a picture of 4 bits, is an error that says so.

`reluva-tool director members <file>` lists the members, and `extract`
writes one as a PNG, WAV or text file. `reluva-viewer` shows them.

## Sources and checks

- **Where the facts come from:** Battlegammon's files. Tonguetwister's
  format notes ([movies.md](movies.md#sources-and-checks)) describe
  `CASt`, bitmaps and `BITD` the same way. The sounds' header was worked
  out from the 27 alone.
- **How it was checked:** all 3,569 `BITD` chunks unpack to just the size
  their rows need, the last byte read. That says nothing of the order of
  the bytes, so every picture was also drawn on one sheet and looked at.
  In the plain ones of 16 bits the top bit of each pixel's first byte is
  0, as it is only if the bytes are together. The samples' form is the
  one of each pair in which neighbouring samples lie closer, in every
  sound. Every picture the 101 film loops name is there, by the list in
  `ccl `. `director.unit.members` reads members made in code, whole and
  damaged.

## Open questions

- The rest of the own parts of a digital video, a transition, a bitmap,
  a film loop and a field.
