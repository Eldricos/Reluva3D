# Rogue Squadron 3D: the front end's bitmaps (`.BM`)

> **Status:** decoded · **Code:** `src/engines/factor5/formats/bitmap.cpp` · **Checked on:** English 1.3, all 9 files · **Confidence:** confirmed unless marked

## Overview

Eight fonts and a cursor, in [`BUNDLE.000`](bundle.md).

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `BM` and two spaces |
| 36 | 4 | Bits a pixel: 8, or 32 |
| 128 | 4 | Width |
| 132 | 4 | Height |
| 136 | 4 | The packed pixels' size |
| 140 | | The pixels, then a palette of 256 colours: red, green, blue, alpha |

The rest of the header isn't worked out.

**Packing:** runs over the whole picture, not line by line. A byte's upper
7 bits are the run's length less one; its lowest is set where one pixel
follows and is repeated, clear where that many follow.

At 32 bits a pixel is taken as blue, green, red, alpha *(guessed)*: only
the cursor has them.

## In Reluva

`factor5::parseBitmap`. The data viewer's *Pictures* page shows them.

## Sources and checks

- **Where the facts come from:** the files' bytes.
- **How it was checked:** each file's packed pixels come to exactly its
  size, and a font was looked at. `factor5.unit.formats` reads files built
  in the test.

## Open questions

- The rest of the header; the fonts' glyphs.
