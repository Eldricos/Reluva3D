# The Mystery of the Mummy: pictures (`.vr`)

> **Status:** decoded · **Code:** `src/engines/phoenixvr/formats/vr.cpp` · **Checked on:** the English release's `.vr` files, every picture and animation frame decoded · **Confidence:** from the code unless marked

## Overview

Every place the player stands is a `.vr` file: a 360° panorama, or a
still picture for close-ups and the menus. It also holds the picture's
animations: doors opening, drawers, the safe's dial, which the scripts
play by name (`Play_Animbloc(cupboard,...)`). The pictures are coded by
4X Technologies' own DCT codec ("Dct.dll - (c) 2001 4X Technologies", in
`game.exe`'s strings), built from JPEG's parts: JPEG's quantisation tables
scaled by a quality, its zigzag order and run/size symbols, and the AAN
fast inverse DCT, with an entropy coding of 4X's own.

## Layout

All numbers are little-endian.

### The chunks

The file is a `HEAD` chunk holding the others; each chunk is a four-letter
tag and a 32-bit size counting its 8-byte header.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `HEAD` |
| 4 | 4 | The file's size |
| 8 | | The chunks, one after another |

| Tag | What |
|---|---|
| `STPC` | A still picture, 640×480 |
| `STWP` | A panorama: six 512×512 faces of a cube |
| `ANWP` | An animation of the picture; none or many, after it |

`game.exe` also takes `0x12fa84ab` for `HEAD`, `0xa0b1c400` for `STPC`
and `0xa0b1c200` for `STWP` (`0x446120`, `0x4463cd`, `0x44618f`); no file
of this game has them.

### A picture's coding

An `STPC` or `STWP` chunk holds a coded picture, and so does each frame
of an animation:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | The quality, 1-100: 100 in every file of the game |
| 4 | 4 | The size of what follows |
| 8 | 4 | The symbols' coded size, *n* |
| 12 | 4 | The number of symbols |
| 16 | *n* | The symbols, Huffman coded |
| | 4 | The coefficients' bits' size, *m* |
| | *m* | The coefficients' bits |
| | 4 | The DC values' size, *k* |
| | *k* | The DC values: a byte for each block of each plane |

The picture is cut into 8×8 blocks, in rows from the top, left to right
in each: a still's 4,800, a panorama's 24,576. Each block has three planes,
Y, Cb and Cr, all at full size, one after another.

### The symbols

In `game.exe`: `0x45b4f0`, which calls `0x45b0e0` (the counts),
`0x45b160` (the tree) and `0x45b4a0` (a symbol).

The symbols are bytes, Huffman coded by a tree the file gives as counts:
a first symbol, a last, a byte for each count between; again until a
first symbol of 0 (the very first may be 0). Symbol 256 is the end of the
stream, with a count of 1. The tree is made by joining the two lightest
nodes (the nodes' order breaking ties: of equal weights, the earlier is the
lighter) into a new one, numbered from 257, until one is left: a 0 bit
goes to a node's lightest child, a 1 to the other. Bits are read from each
byte's highest.

Each symbol is JPEG's: 0 ends the block, 0xf0 skips sixteen zero
coefficients, and any other has the zeros to skip in its high four bits
and the size of the coefficient's value in its low four.

### The coefficients' and DC values' bits

In `game.exe`: `0x44f3b0`, a block's three planes.

Both are read from each byte's highest bit, the first read being the
value's lowest. A block's plane is:

1. its DC value: 8 bits, signed (-128..127), not predicted from the
   block before;
2. its other 63 coefficients, in zigzag order, by the symbols: for a
   value of *s* bits, *s* bits from the coefficients' bits; as JPEG's, a
   value whose top bit is 0 is negative (*v* − 2^*s* + 1).

The last values read may run a few bits past the end of their stream;
`game.exe` reads on into the bytes after it, which for the coefficients
are the DC values' size and values, in the same buffer. The last blocks
of most pictures and frames take bits from there: 211 of the release's
266 files decode otherwise if they're read as zeros. No picture reads
past the DC values.

### Dequantising and the inverse DCT

In `game.exe`: `0x44f350` (the tables), `0x44f870` (the IDCT), `0x44f110`
(its last step's table).

Each coefficient is multiplied by its table's entry: JPEG's example
tables (luminance for Y, chrominance for Cb and Cr), scaled by the
quality as the IJG library scales them (below 50: 5000 ÷ quality;
above: 200 − 2 × quality; then (entry × scale + 50) ÷ 100), kept to
8..255 (where the IJG library keeps them to 1..255: at quality 100 every
entry is 8), then times the AAN IDCT's scale for that coefficient, ÷ 8192.

The inverse DCT is the AAN algorithm in 16.16 fixed point (multiplying by
1.414213562, 1.847759065, 1.082392200 and −2.613125930, each product
shifted right 16), on the columns, then the rows, with no scaling between.
Each result is divided by 16, toward zero, and kept to −128..127.

### Colour

In `game.exe`: `0x450b10` (a panorama's) and `0x452680` (a still's), from
the tables `0x44f110` makes; then `0x44ffb0` (a panorama's dither) and
`0x4506a0` (a still's), for a 5-6-5 display; `0x44fb10` and `0x450200`
for a 5-5-5 one (by the display's format, 0xf for 15 bits, 0x4462ba,
0x4464b2).

Y + 128, Cb and Cr are turned into RGB by JFIF's formulas in 16.16 fixed
point, each term truncated on its own: R = Y + 1.402 Cr, G = Y − 0.34414
Cb − 0.71414 Cr, B = Y + 1.772 Cb. The fractions are kept, in a plane for
each channel 9 rows high and as wide as the picture.

The picture is taken to 16-bit colour 8 rows at a time, as its blocks
are decoded (0x452020, 0x453b90):

1. **A row of blocks** is turned into colour, into the planes' first 8
   rows.
2. **The ninth row**, the error the 8 rows before passed down, is added
   to the first, then cleared (0x452187).
3. **Each pixel**, row by row, left to right: its channels kept to 0..255
   (stored back), the pixel written as 5-6-5 from their top bits (R & 0xf8
   << 8, G & 0xfc << 3, B >> 3), and each channel's error (what the 5 or
   6 bits leave) halved: half to the pixel on its right, half to the one
   below. A row's last pixel passes nothing on.

So the error runs down the whole picture, a panorama's from tile to tile
and face to face, as they're stored.

### A panorama's faces

A panorama is decoded as a strip 256 wide and 6,144 high: 24 tiles of
256×256, four to a face. A face's tiles are its top left, top right,
bottom right and bottom left quarters, in that order. The faces are four
sides, then the ceiling, then the floor; which side is which way, and how
the ceiling and floor are turned, is for the panorama's drawing to settle
*(seen, not traced)*.

### Animations

In `game.exe`: the `ANWP` reader, from `0x4465e4`.

| Offset | Size | Field |
|---|---|---|
| 8 | 32 | Its name, ended by a zero: the rest of the field may hold leftovers (`enigma`, then `AB.vr`) |
| 40 | 4 | The number of frames |
| 44 | | The frames |

Each frame:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `FRAM` |
| 4 | 4 | The frame's size, from its tag; 8 for a frame that changes nothing, which has nothing more |
| 8 | 4 | The number of blocks, *n* |
| 12 | 4 × *n* | Each block's place: the index of its top-left pixel in the picture as decoded, x + y × width (a panorama's strip, 256 wide) |
| | | The blocks, coded as a picture is ([A picture's coding](#a-pictures-coding)), in the same order |

A frame changes the picture for good: the next frame is coded against
what the last left.

A frame is decoded by a second copy of the codec in `game.exe` (0x457450,
from 0x446890), its tables, symbols and inverse DCT as the picture's, but
not its colour:

- **The colour** (0x454ca0) is in whole numbers, each division toward
  zero: R = Y + 8 Cr / 5, G = Y − Cb / 3 − 4 Cr / 5, B = Y + 2 Cb, with Y
  + 128. Beside the picture's formulas, its red is stronger by 0.2 Cr and
  its blue by 0.23 Cb.
- **The dither** (0x454dc0 for 5-6-5, 0x455460 for 5-5-5, by the depth
  the frame is drawn at, 0x45755b) is each block's alone, nothing passed
  from one to the next: Floyd and Steinberg's weights, 7/16 to the next
  pixel and 3, 5 and 1/16 to the three below, behind, under and ahead;
  the even rows left to right, the odd right to left, the pixel at each
  row's right end passing nothing on; each channel kept to 0..255 and its error what its 5
  or 6 bits leave. The block is 9 rows of 8 one after another (0x457504:
  4 × 72 bytes a channel), so an even row's first pixel gives its 3/16 to
  its own row's last, and an odd row's last gives its 7/16 and 1/16 to the
  row above's and its own; the ninth row is never read.

## In Reluva

`src/engines/phoenixvr/formats/vr.cpp` reads the chunks (`parseVr`),
decodes a picture to RGBA (`decodeVrPicture`) and a frame onto it
(`applyVrFrame`), and takes a face out of a panorama's strip
(`panoramaFace`), in 16-bit colour as `game.exe` on a 5-6-5 display or,
by the `colour` setting, in the codec's 24 bits with no dither
([colour.md](../systems/colour.md)); the frames each in their own
decoder's colours either way. A 5-5-5 display's dithers aren't followed.

`reluva-tool phoenixvr vr-info <file.vr>` says what a file holds,
`reluva-tool phoenixvr vr-decode <file.vr> <dir> [animation]` writes the
picture (a panorama's six faces) and an animation's frames as PNG files,
and `reluva-tool phoenixvr vr-check <folder>` decodes every picture and
frame in a folder.

## Sources and checks

- **Where the facts come from:** `game.exe`'s code at the addresses
  given; the chunks' layout from the files, then the code. JPEG's tables
  and zigzag order, the IJG library's quality scaling and the AAN
  algorithm are published, and were recognised in the code by their
  numbers.
- **How it was checked:** every picture and every animation frame of the
  English release decodes with no error, each symbol stream to exactly its
  header's count; pictures
  and frames looked at (the main menu, the hall's panorama, the cupboard
  opening in `level1\warpdd.vr`); the unit tests (`phoenixvr.unit.vr`) on
  blocks coded by hand. Against `game.exe`'s own decoders run under
  emulation (unicorn: 0x452020 for a panorama, 0x453b90 for a still and
  0x457450 for a frame, at 16 bits, the allocator stood in for): every
  picture of the release and every frame of its animations, each applied
  in the file's order, the same 5-6-5 colour at every pixel.

## Open questions

- How fast an animation plays. The scripts' `Play_Animbloc(name,
  variable, 1, n)` ends in 30 in 527 of 553 calls (25, 20, 50, 16, 15,
  10 or a variable in the rest), likely frames a second *(inferred)*; the viewer
  plays them at 30 until the command is read in `game.exe`.
