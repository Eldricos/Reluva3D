# Macintosh pictures

## What it is

A PICT (`.pct`, `.pic`) is a recording of QuickDraw's drawing orders,
which old Macintosh and QuickTime programs used for bitmaps. Reluva reads
it in `src/video/pict.cpp` (`reluva::pict::decode`).

## What Reluva supports

- **Version 2 pictures** whose drawing is bitmaps: QuickDraw's own, with a
  palette (8 bits) or direct colour (16 and 32), packed or not; and ones
  of [QuickTime's codecs](quicktime.md). Several bitmaps are put together,
  as are the bands QuickTime cuts a picture into.
- **Not handled:** version 1, lines, shapes and text, clipping, drawing
  modes other than copying, masks, and stretching: a bitmap goes at its
  own size where its order says.

## The format

Every number is big-endian; a rectangle is top, left, bottom, right.

- 512 bytes for the program that wrote it, a 16-bit size (its low half
  only), the picture's rectangle, then orders. Orders are 16-bit, on even
  bytes. The first are the version (0x0011, 0x02FF) and a header (0x0C00).
- **Bitmaps:** 0x0098 (packed, with a palette) and 0x009A (direct). Each
  has a pixel map (row bytes with the top bit set, its rectangle, how it's
  packed, bits a pixel, parts), its palette if it has one, the rectangles
  taken from and drawn to, and the drawing mode; then the rows.
- **Rows** of 8 bytes or more are PackBits, each after its packed size (a
  byte, or 16 bits where rows are over 250 bytes): whole bytes for
  8-bit pictures, 16-bit units for 16-bit ones, and for 32-bit ones each
  part's bytes in turn (all the row's reds, greens, then blues). With four
  parts there's one before the reds, which QuickDraw doesn't use; some
  programs keep alpha there, as The Crystal Key's main menu does. It's
  read only when asked for (`Alpha::kKeep`).
- **QuickTime's** order, 0x8200, has a 32-bit size, a version, a matrix
  that places the picture (its last row's first two numbers, 16.16 bits),
  a matte, the drawing mode, the source rectangle, an accuracy, a mask, an
  image description as in a movie, and the coded picture.

## Sources and checks

- **Where the facts come from:** Apple's *Inside Macintosh: Imaging With
  QuickDraw*, appendix A, and *Inside Macintosh: QuickTime* for the
  compressed order.
- **How it was checked:** `common.unit.quicktime` decodes one of each kind made in code.
  Every PICT on The Crystal Key's CDs decodes, and was looked at on contact
  sheets, but for two that no document uses and that hold no picture
  (`PlateDrillAway.pct`, `PlateDrillOut.pct`).
- **Confidence:** published.

## Used by

- **`ishell`**: The Crystal Key's pictures
  ([its README](../../engines/ishell/games/crystalkey/README.md)).
