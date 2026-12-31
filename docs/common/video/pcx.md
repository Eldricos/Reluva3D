# PCX pictures

## What it is

`src/image/pcx.cpp` (`reluva::image::decodePcx`) reads ZSoft's PCX
pictures; `reluva::image::decode` calls it for files that start as one.

## What Reluva supports

Run-length encoded pictures of 8 bits a pixel with 256 colours, whose
palette indices it also gives, and of 24-bit colour in three planes.
Those of 1, 2 or 4 bits a pixel, uncompressed ones and grey ones without a
palette aren't read.

## The format

Numbers are little-endian. The header is 128 bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | 10 |
| 1 | 1 | Version: 5 |
| 2 | 1 | 1, run-length encoded |
| 3 | 1 | Bits a pixel in each plane: 8 |
| 4 | 8 | Left, top, right and bottom, 16 bits each; the last two are inside the picture |
| 65 | 1 | Planes: 1, or 3 for red, green and blue |
| 66 | 2 | Bytes a row in each plane, at least the width |

The rows follow from the top, each its planes in turn. A byte of 0xc0 or
more is a run: its low 6 bits are how many times the next byte comes. Any
other byte is itself. A run doesn't go on into the next row here; what's
over is left out.

A picture of 256 colours ends in 769 bytes: 12, then red, green and blue
for each colour.

## Sources and checks

- **Where the facts come from:** ZSoft's published *PCX Technical Reference
  Manual*.
- **How it was checked:** `common.unit.pcx` reads one of each kind made in
  code, and copies cut short and damaged. All 258 pictures of Mini Golf
  Master 2 are read.
- **Confidence:** published.

## Used by

- **`lithtech`**: Mini Golf Master 2's menus, panels, course signs and
  letters, in its data viewer
  ([its files](../../engines/lithtech/games/mgm2/formats/files.md#inside-the-archive)).
