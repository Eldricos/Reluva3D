# Sorenson Video 1

## What it is

Sorenson Video (`SVQ1`) was QuickTime's main codec for film from QuickTime
3 (1998) until Sorenson Video 3. Reluva decodes it in
`src/video/svq1.cpp` (`reluva::svq1::Decoder`); its code tables and
vectors are in `svq1_tables.cpp`. The files around it are
[QuickTime movies](quicktime.md).

## What Reluva supports

- Intra and inter frames, frames that no other is built on, all seven
  numbered sizes and written ones, the scrambled header, and the text and
  checksum a header can hold (passed over, not checked). Output: the three
  planes, and RGBA32.
- **Not handled:** nothing known. Only frame codes 0x20 and 0x40 have been met.

## The format

Bits are read from the highest of each byte down.

### The frame's header

- A **code** of 22 bits: 0x20 for a plain frame. A code with neither 0x20
  nor 0x40 in it isn't a frame.
- For codes other than 0x20 the frame is **scrambled**: of the 32-bit
  words after the first, each of the first four is swapped by halves and
  XORed with word 7 less its number (0x668372f0) *(from the code)*.
- 8 bits of frame number, then the **type** in 2 bits: 0 intra, 1 inter,
  2 inter that nothing is built on.
- An intra frame goes on: a checksum of 16 bits if the code is 0x50 or
  0x60; a **text**, its length in the first byte, if `(code ^ 0x10) >=
  0x50`, which 0x40 meets *(from the code; the write-up has it as greater
  than)*; 5 bits unused; a 3-bit **size**: 160x120, 128x96, 176x144,
  352x288, 704x576, 240x180, 320x240, or 7 for a width and a height of 12
  bits each.
- Every frame then has two bits, each with more after it if set: 2 bits
  of checksum flags and 2 that are 0; and 8 bits of flags, then bytes of
  extra data with a 1 before each and a 0 after the last.

### The planes

Luma, then the two chroma planes, which have a sample for every 4x4
pixels. Each is coded as 16x16 blocks, left to right and top to bottom, its
size rounded up to them.

- **Splitting:** a block starts at level 5 (16x16). A bit of 1 halves it:
  16x16 into two 16x8, those into two 8x8, then 8x4, 4x4 and 4x2 (level
  0), which has no such bit. The bits come breadth first: all of a level's
  parts before the next level's.
- **A part's code:** how many **stages** it has, from its level's table:
  code 0 leaves it as it was (inter) or clears it to 0 (intra), code 1 has
  a **mean** alone, and codes 2 to 7 a mean and 1 to 6 vectors, each 4 bits. A part has vectors only up
  to level 3 (8x8).
- **The value** of a pixel is the mean plus each vector's number there; an
  inter part adds that to the prediction. Limits are 0 and 255.

### Inter blocks

- **Block types:** `1` skipped, `01` one motion vector, `001` four (one a
  quarter), `000` intra.
- **Motion vectors** are in half pixels. Each part is coded as its
  difference from the median of three blocks' vectors (left, above, above
  right; just the left one in the first row), and wraps to -32 to 31
  (0x66837fa0) *(from the code)*. Outside the plane its edge goes on. Half
  pixels are averaged, rounding up:
  of two pixels, or of four, with 2 added before dividing.

### The tables

They're in QuickTime itself, `QuickTime.qts`, as `CODECTABLES` resources:

- **16009, the codes:** 32-bit little-endian entries, the code in the low
  24 bits and 8 times its length in the top 8. In order: 512 inter means
  (-256 to 255), 256 intra means, 64 motion values (-32 to 31), 4 block
  types, and stage counts from level 5 to 0, 8 each, intra then inter.
- **16008, the vectors:** for level 3 to 0, intra then inter: 6 stages of
  16 vectors of signed bytes. An 8x8 one is stored as its four 4x4
  quarters, an 8x4 one as its two halves.

Every table's codes fill the code space exactly, but the motion one,
which leaves one code unused.

### Colour

Y, U and V are taken as BT.601's, 16 to 235, with each chroma sample used
for all its 16 pixels *(confirmed)*: a frame of The Crystal Key's intro
has these colours in a recording of the original, and not those of the
full range, 0 to 255.

## Sources and checks

- **Where the facts come from:** the written description by Mike Melanson
  and Ewald Snel (*Description of the Sorenson Vector Quantizer #1 Video
  Codec*, `svq1-format.txt` on multimedia.cx, and MultimediaWiki's
  "Sorenson Video 1"), which leaves the tables out. The tables, and what
  is marked from the code, come from QuickTime 4.0.3's `QuickTime.qts`
  (loaded at 0x66800000), from the installer on The Crystal Key's first
  CD. No other decoder's source was read.
- **How it was checked:** all 126 Sorenson tracks on The Crystal Key's CDs, 22,701
  frames: every byte of all three planes is what FFmpeg decodes.
  `common.unit.quicktime` decodes frames made in code: one shade, a block
  split down to 4x2 with vectors, a scrambled header with a text, a
  skipped block, a half-pixel motion vector, and damaged frames.
- **Confidence:** published unless marked; the tables are from the code.

## Used by

- **`ishell`**: The Crystal Key's films
  ([its README](../../engines/ishell/games/crystalkey/README.md)).
