# Apple Animation

## What it is

Apple Animation (`rle `) is QuickTime's lossless run-length codec, for
computer pictures. Reluva decodes it in `src/video/qtrle.cpp`
(`reluva::qtrle::Decoder`).

## What Reluva supports

24 and 32-bit pictures; a 32-bit one keeps its alpha. Those of 1 to 16
bits aren't read: no game has needed them.

## The format

- A frame is its size in 32 bits and a 16-bit header. With 8 in the
  header, a first line, a 16-bit gap, how many lines and a gap follow, and
  only those lines changed; without, all of them. A frame under 8 bytes
  changes nothing.
- **A line** starts with a byte of pixels to skip, plus one. Then codes, a
  signed byte each: over 0, that many pixels as they are; under -1, one
  pixel that many times; 0, another skip byte; -1, the line's end.
- **A pixel** is red, green, blue; or alpha, red, green, blue.

## Sources and checks

- **Where the facts come from:** MultimediaWiki's "Apple QuickTime RLE".
- **How it was checked:** `common.unit.quicktime` decodes whole and part frames made
  in code, and one that runs past its line. The 3 tracks on The Crystal
  Key's CDs match FFmpeg's decoding, pixel for pixel.
- **Confidence:** published.

## Used by

- **`ishell`**: The Crystal Key's three films in it
  ([its README](../../engines/ishell/games/crystalkey/README.md)).
