# Microsoft Video 1

## What it is

Microsoft Video 1 (`CRAM` or `MSVC`, either case) came with Video for
Windows, and many early CD-ROM movies were made with it. Reluva decodes it
in `src/video/msvideo1.cpp` (`reluva::msvideo1::Decoder`); the AVI files
around it are read by [avi.md](avi.md)'s reader, which picks this decoder
by the stream's handler or its `strf` compression.

## What Reluva supports

- **16-bit pictures** (RGB555) and **8-bit** ones (indices into the
  palette after `strf`'s header). Output: RGBA32, each 5-bit colour
  widened to 8 by repeating its top bits, or, for a program Reluva hosts,
  with zeros, as Windows' codec did. Palette changes within a movie
  recolour what's already drawn too.

## The format

- The picture is 4x4 blocks, left to right along a row of blocks, the rows
  from the bottom of the picture up. A frame is the blocks' codes one after
  another; it has no header. A frame of size 0 is a dropped one.
- Each block starts with two bytes, a and b:
  - b from 0x84 to 0x87 skips ((b − 0x84) × 256 + a) blocks, this one
    included: they keep the picture before;
  - b below 0x80: a and b are the block's 16 flags (a's bit 0 first), and
    two colours follow. A flag set picks the first colour of its pair,
    clear the second; flags run from the block's bottom row's left pixel,
    along each row and up;
  - in 16 bits, when the first colour's top bit (0x8000) is set, eight
    colours follow instead: a pair for each quarter of the block, bottom
    left, bottom right, top left, top right;
  - in 8 bits, b of 0x90 or more is the eight colours' code instead;
  - any other b fills the block with one colour: (b × 256 + a) in 16 bits,
    a in 8.
- In 16 bits a colour is two bytes, little-endian, 5 bits each of red,
  green and blue from the top; in 8 bits it is one byte.

## Sources and checks

- **Where the facts come from:** the format as MultimediaWiki's
  "Microsoft Video 1" page describes it; the code is new. It came to
  Reluva with the `scoobydoo` engine.
- **How it was checked:** `common.unit.video` decodes frames built in code
  (two colours, one colour, a skip, the four pairs, an 8-bit frame with
  its palette, frames cut short) and AVIs holding them. Every pixel of
  every frame of Jinx at the Sphinx's two 16-bit logos (`TLClogo.AVI`, 134
  frames, and `IBSlogo.avi`, 175, both 640x480) matched FFmpeg's decoding.
  No 8-bit movie has been tried yet.
- **That Windows' codec widens with zeros** is told by LEGO Chess: it cuts
  out a film's background by the 24-bit colour 0x808090 exactly (0x4011d2),
  which the film has as 16, 16, 18 of 31, and a recording of the game shows
  it cut out *(confirmed)*. `common.unit.frame_decoder` has that colour.
- **Confidence:** published unless marked.

## Used by

- **`scoobydoo`**: Jinx at the Sphinx's logos, through the AVI reader
  ([running.md](../../engines/scoobydoo/games/jinx/systems/running.md)).
