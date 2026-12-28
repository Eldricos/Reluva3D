# TIFF pictures

## What it is

`src/image/tiff.cpp` (`reluva::image::decodeTiff`) reads the plainest TIFF
pictures; `reluva::image::decode` calls it for files that start as one.

## What Reluva supports

The first picture of a file, in either byte order: red, green and blue of
8 bits, not compressed, in strips. Samples past the third are left out.
Compressed, tiled, grey, palette and planar ones aren't read.

## The format

- The file starts with `II` (little-endian) or `MM` (big-endian), the
  number 42, and where its first directory is.
- A directory is a count, then fields of 12 bytes: a tag, a type (3 is 16
  bits, 4 is 32), a count, and the values, or where they are if they take
  over 4 bytes.
- The tags used: 256 width, 257 height, 258 bits a sample, 259
  compression (1, none), 262 kind of colour (2, RGB), 273 where each strip
  is, 277 samples a pixel, 278 rows a strip, 284 planes (1, together).

## Sources and checks

- **Where the facts come from:** Aldus's published *TIFF Revision 6.0*.
- **How it was checked:** `common.unit.image` reads one of two strips made in code,
  and one cut short.
- **Confidence:** published.

## Used by

- **`ishell`**: The Crystal Key's one TIFF picture, a sunbeam
  ([its README](../../engines/ishell/games/crystalkey/README.md)).
