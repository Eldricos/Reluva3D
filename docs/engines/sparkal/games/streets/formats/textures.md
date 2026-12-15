# Streets of SimCity: the texture files (`.BMP`)

> **Status:** decoded · **Code:** `src/engines/sparkal/formats/textures.cpp` · **Checked on:** the English 1.0 CD's five · **Confidence:** confirmed unless marked

## Overview

Of the CD's 330 files named `.bmp` (284 of them in `bmp\` and its
folders), five in `bmp\` aren't Windows bitmaps: `SIM3D.BMP` (171
pictures, the models' textures), `SKY.BMP` and `SKYDARK.BMP` (12 each:
a sky of 640 by 200, then 11 atlases of 256 by 256 like `SIM3D.BMP`'s,
of walls and ground), `TILED1.BMP` (one of 256 by 256) and `PANELS.BMP`
(two). They hold pictures of 8 bits a pixel,
without a palette. The rest are ordinary 8-bit Windows bitmaps, each
with its own palette: the menus, the dashboard, the cars in the lot.

The program loads `SIM3D.BMP` (`0x4dc2c5`) with the three model files,
and `TILED1.BMP` after them (`0x4dc3c4`), saying "Unable to load tiled1
bmp" if it can't and "Done Tiling Textures" after *(from the code)*.

## Layout

All numbers are little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | The file's length |
| 4 | 4 | 0 |
| 8 | 4 | How many pictures |
| 12 | 4 | How many pictures, again |
| 16 | 12 each | A list: each picture's width and height, then 4 bytes, 0 in four of the files and different on each picture in `PANELS.BMP`: left as they were in memory *(inferred)* |
| | | The pictures, one after the other, to the end of the file |

### A picture

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Its width, as in the list |
| 4 | 4 | Its height, as in the list |
| 8 | 4 | 0 |
| 12 | 4 each | For each row, from the top, where it starts, from the first pixel |
| | width × height | The pixels, palette indices |

In every file on the CD each row starts where the one before it ends:
row *n* at *n* times the width. The reader goes by the offsets all the
same.

### The palette

The pictures have none; drawn with the models' palette (`CMAP` in
`geo\SIM3D1.MAX`, [max.md](max.md#cmap-the-palette)) they look as they
should: brick and windows, trees, the sky. Colour 0, which the palette
leaves green, is round the trees, the fire and the smoke: what's see-
through *(inferred)*. Whether the game draws them with that palette or
one of its own isn't known.

## In Reluva

`TextureFile` (`src/engines/sparkal/formats/textures.cpp`) reads a file:
each picture's size and pixels, checking each against the list and the
file's length, and every row's offset within its pixels.

- **The data viewer's pictures page** shows every `.bmp` in `bmp\` and
  its folders: a texture file a picture at a time (Left, Right), with
  the models' palette; a Windows bitmap with its own. The models' page
  draws their faces with `SIM3D.BMP` ([max.md](max.md#textures)).
- **`reluva-tool sparkal textures <file.BMP>`** gives each picture's
  size; given a model file and a folder too, it writes each picture there
  as a PNG with the model file's palette, colour 0 clear.

## Sources and checks

- **Where the facts come from:** the CD's five files, compared with a
  script; the loading order and its messages from `Streets.exe`
  (`0x4dc2a0` to `0x4dc3f0`).
- **How it was checked:** all five read to their last byte by
  `reluva-tool sparkal textures`, and their pictures looked at; every
  Windows bitmap in `bmp\` drawn by the viewer; `sparkal.unit.textures`
  reads files built in the test, rows in order and rows stored bottom
  first, and refuses damaged ones (a wrong length, counts that differ,
  a picture whose size isn't the list's, a row past its pixels, a
  picture cut short, bytes after the last).

## Open questions

- What `PANELS.BMP` and `TILED1.BMP` are for, and what the game does in
  "tiling" its textures.
- Whether the game draws the pictures with the models' palette.
