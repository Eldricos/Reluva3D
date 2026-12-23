# Uncompressed video and Microsoft RLE

## What it is

The two plainest ways an AVI keeps its picture: each frame a Windows
bitmap's pixels as they are, or in the bitmap's own run-length coding,
where a frame draws only what changed. Decoded by
`src/video/dib_video.cpp` (`DibVideoDecoder`, `RleVideoDecoder`), for the
[AVI](avi.md) reader.

## What Reluva supports

- Uncompressed (`BI_RGB`, and the codes `DIB `, `RGB ` and `RAW `): 1, 4 and
  8 bits with a palette, 16 (RGB555), 24 and 32 bits; rows from the bottom
  up, or from the top down when the header's height is negative.
- Microsoft RLE (`BI_RLE8`, `BI_RLE4`, `MRLE`) in 8 and 4 bits.
- Palette changes, which recolour what's already drawn too.

Left out: 16 and 32 bits with their own colour masks (`BI_BITFIELDS`).

## The format

Rows of an uncompressed frame start on multiples of 4 bytes.

An RLE frame is pairs of bytes, drawn from the bottom left corner:

| First | Second | |
|---|---|---|
| 1–255 | a value | a run of that many pixels: of one colour in 8 bits, of two in turn, high half first, in 4 |
| 0 | 0 | on to the start of the next row up |
| 0 | 1 | the end of the frame |
| 0 | 2 | two more bytes: move so far right, and so far up |
| 0 | 3–255 | that many pixels follow, padded to 16 bits |

What isn't drawn stays as it was in the frame before. A frame exactly as
long as an uncompressed one is taken for one *(inferred)*: writers put them
among the others.

## Sources and checks

- **Confidence:** published: Microsoft's
  [bitmap compression](https://learn.microsoft.com/en-us/windows/win32/gdi/bitmap-compression)
  page.
- **Checked** by `common.unit.video` on AVIs built in the test, and by hand
  against FFmpeg 6.1.1: seven movies it encoded, 20 frames each, in RLE8
  and in every uncompressed depth but 4 bits, matched on every pixel. No
  game's movie has been tried.

## Used by

- The [AVI](avi.md) reader. No game known to need it yet.
