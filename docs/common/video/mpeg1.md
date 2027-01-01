# MPEG-1 films

## What it is

MPEG-1's video (ISO/IEC 11172-2) and the files it comes in (ISO/IEC
11172-1), `.mpg` and `.dat` most often: pictures each made from the ones
around it, with MPEG audio beside them. Reluva reads them in `src/video/`:
`mpeg1_film.cpp` (`reluva::mpeg1::Film`) a file, and `mpeg1_video.cpp`
(`VideoDecoder`) its pictures. The sound is
[the MP3 decoder's](../../../src/audio/mp3.h), which reads all three layers.

## What Reluva supports

- **Files:** a program stream, or a video stream by itself, known by how
  it starts, not by its name. Of a program stream, its first video stream
  and its first sound stream.
- **Pictures:** I, P and B, of any size, with half-sample and whole-sample
  vectors and matrices of the stream's own. Sequence headers may change
  the matrices, but not the size.
- **Any picture at any time:** a film is taken whole, its pictures listed
  by the order they're shown in. To go to one, the nearest I picture before
  it and those it needs are decoded.
- **Output:** the planes, and RGBA.

Not supported:

- MPEG-2, which is refused.
- D pictures, which are only for a quick look through a film, and are left
  out.
- The times in the packets: pictures follow each other at the sequence's
  rate, and the sound starts with the first. That's so in every file seen.

## How it works

### The file

Everything starts at a start code: 0, 0, 1 and a byte that says what.

| Code | What | Read |
|---|---|---|
| `ba` | A pack: 8 more bytes, the first of them `0010` and four bits more. MPEG-2's begins `01` | skipped |
| `bb` and up | A packet, or the system header: its length in two bytes, then that many | |
| `c0` to `df` | of sound | the first of these seen |
| `e0` to `ef` | of video | the first of these seen |
| `b9` | The end | |

A packet of sound or video begins with any number of `ff` bytes; the
buffer's size, two bytes from `01`; and its times, 5 bytes from `0010`, 10
from `0011`, or the one byte `0f` for none. The rest joins the stream, which
may be cut anywhere.

### The pictures

- A picture is in macroblocks of 16 x 16, each six blocks of 8 x 8: four of
  luma, and one each of Cb and Cr at half the size.
- I pictures stand alone; P are made from the I or P before; B from those on
  both sides, and no other from them. So they're coded in another order
  than they're shown in: an I or P is shown once the next is reached.
- What a slice holds that can't be read is left as it was in the picture
  before, and decoding goes on at the next slice.
- **The inverse DCT** is in whole numbers, 11 bits for each constant. The
  standard leaves its rounding open, within limits, so decoders differ by a
  little, which adds up until the next I picture.
- **Colours** are ITU-R BT.601's, luma 16 to 235, each chroma sample on its
  four pixels.

## Sources and checks

- **Where the facts come from:** ITU-T H.262 (07/95), MPEG-2's video
  standard, from the ITU's site. Its annex B has the code tables, which are
  MPEG-1's, and its annex D.9 lists all that MPEG-1 does another way: how
  coefficients are made odd, the stuffing, the escape, whole-sample
  vectors and D pictures *(published)*. The layout of packs and packets was
  worked out from the files below, and its rarer parts are *(inferred)*. No
  decoder's source was read.
- **How it was checked:** all 59 of Galaxy Angel's films (January 2027),
  59,980 pictures of 640 x 480 and 320 x 240, against FFmpeg run as a
  program: the same number of pictures in each file, and no sample further
  than 5 of 255 from its own. 2 to 4 in a hundred differ at all, from the
  transforms' rounding. The sound of 4 of them differs by at most 2 of
  32,768. Three films' pictures in 400 random orders are the same as in
  theirs.
- A picture of 640 x 480 takes 1.6 ms at most on average, and the slowest
  16 ms.
- `common.unit.mpeg1` checks films written in the test: pictures of each
  type, the transform against its definition, packets cut anywhere, going
  from any picture to any other, and damaged files.
- **Confidence:** confirmed unless marked.

## Used by

- **[DirectShow](../x86/directshow.md)**, for the programs in the emulator;
  so **`ikusa`**: Galaxy Angel's
  [movies](../../engines/ikusa/games/galaxyangel/formats/movies.md).
