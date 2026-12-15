# Streets of SimCity: the 3D models (`.MAX`)

> **Status:** partial · **Code:** `src/engines/sparkal/formats/max.cpp` · **Checked on:** the English 1.0 CD's `geo\SIM3D1.MAX` to `SIM3D3.MAX` · **Confidence:** confirmed unless marked

## Overview

Every model the game draws is in three files in `geo\` on the CD (they
aren't installed): the buildings, roads and signs of a city, the cars,
the weapons and their shields. `SIM3D1.MAX` holds 184 models,
`SIM3D2.MAX` 216, `SIM3D3.MAX` 131: 531 in all, numbered 0 to 530 across
the three, no number twice. The program names the files at `0x5e938c`
(the `.data` strings `SIM3D1.MAX` to `SIM3D3.MAX`).

The format is Maxis's composite mesh, SimCopter's too. A file is a
directory of sections; a palette, `CMAP`; and `GEOM`, the models, each its
points and its faces. Their textures are the pictures of `bmp\SIM3D.BMP`
([textures.md](textures.md)), which the program reads with the models
(`0x4dc2c5`).

## Layout

All numbers are little-endian. A point's axes, a model's radius and a
face's texture coordinates are 16.16 fixed point. Names are 17 bytes,
ending at their first 0; the bytes after it are whatever was in memory.

### The directory

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `DIRC` |
| 4 | 4 | The file's length |
| 8 | 4 | How many sections: 2 in each file |
| 12 | 8 each | Each section's tag (`CMAP`, `GEOM`) and the offset in the file where it starts |

The program finds `GEOM` and `CMAP` by walking these 8-byte entries
(`0x4b16f4`, `0x4b190b`), then seeks to the offset and checks the tag is
there again (`0x4b176b`, `0x4b1982`) *(from the code)*.

### CMAP: the palette

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `CMAP` |
| 4 | 4 | The section's length, from its tag |
| 8 | 4 | How many palettes: 1 in each file |
| 12 | 21 each | Each palette's name (17 bytes, `CMAP`) and the offset in the file of its colours |

The program reads the palettes' entries as 21 bytes each (`0x4b19f4`)
*(from the code)*. The colours are 256 of 3 bytes, red, green and blue,
at file offset 61 in all three files. Entries 0 to 9 and 246 to 255 are pure green but for
254 (cyan): the colours Windows keeps for itself, left as a placeholder
*(inferred)*. The others run in ramps of 16, dark to light.

### GEOM: the models

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `GEOM` |
| 4 | 4 | The section's length, from its tag, to the end of the file |
| 8 | 4 | How many entries the table has: one more than the models |
| 12 | 4 | How many models |
| 16 | 4 | The table's offset in the file |
| 20 | 4 | The offset of the table by number |

The table has an entry for the file as a whole, then one for each
model, in the order of the models in the file. The program reads them as
53 bytes each (`0x4b17a5`) *(from the code)*.

| Offset | Size | Field |
|---|---|---|
| 0 | 17 | The name: the file's (`sim3d1`), or the model's (`PO210`, `STREETS_HUNTER`) |
| 17 | 4 | The model's offset in the file; the first model's, in the first entry |
| 21 | 4 | How many models: 1, or all of them in the first entry |
| 25 | 4 | 0 |
| 29 | 4 | How many points its faces use in all, counting each face's |
| 33 | 8 | 0 |
| 41 | 4 | How many faces |
| 45 | 4 | How many points |
| 49 | 4 | 0 |

The first entry's numbers are the sums of the others'. The table by
number has an entry for each model, in another order: the model's
number, then the fields of its entry above from offset 17 but for the
count of models. The program reads them as 36 bytes each (`0x4b17c5`)
*(from the code)*.

### OBJX: a model

The models fill the file from the end of the table by number, one after
the other.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `OBJX` |
| 4 | 4 | Its length, less these first 12 bytes |
| 8 | 2 | How many points |
| 10 | 2 | How many faces |
| 12 | 4 | 0 |
| 16 | 4 | Its radius |
| 20 | 4 | 0 |
| 24 | 88 | Another name, its artist's: `Object01`, `sin132`, `yoko ono` |
| 112 | 8 | Not known: often one byte repeated |
| 120 | 4 | Its number, as the game knows it |
| 124 | 12 each | The points: x, y and z |
| | | The faces, to its end |

The y axis is up: a 1 by 1 tile's base (`BASE1X1R`) is a square 64 wide,
from −32 to 32 in x and z, at a y of 0. No face uses the first point,
which is often not the model's middle nor 0, 0, 0; what it's for isn't
known.

### FACE: a face

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `FACE` |
| 4 | 4 | Its length: 21 bytes and 10 for each point |
| 8 | 2 | How many points |
| 10 | 2 | Flags: not known, but each type has its own value but type 15, which has 2 |
| 12 | 2 | 1 on the faces of type 25, 0 on all others but a few |
| 14 | 4 | Not known |
| 18 | 1 | Its type: how it's drawn (below) |
| 19 | 1 | A colour of the palette, or the texture, by type |
| 20 | 1 | 0 but on type 18 |
| 21 | 2 each | Its points, by their number in the model; never 0 |
| | 8 each | A texture coordinate for each point: u and v. On some faces, −32768 (`0x80000000`) |

The types, with what the published write-up (below) says they are,
seen on the CD as these counts:

| Type | Faces | Points | What |
|---|---|---|---|
| 2 | 166 | 2 | A billboard |
| 11 | 1,730 | 3 to 14 | Translucent |
| 13 | 9,947 | 3 to 6 | Textured |
| 15 | 3,554 | 3 to 6 | Flat, in one colour of the palette |
| 18 | 18,995 | 3 to 6 | Textured from an atlas; its byte at 20 says which part |
| 19 | 4,286 | 3 to 6 | A gradient |
| 20 | 184 | 2 | A line |
| 25 | 173 | 1 | A light |
| 26 | 29 | 1 | Smoke |

### Textures

A face of type 13 is drawn with the picture of `SIM3D.BMP` its byte at
19 numbers, its coordinates 0 to 1 across the picture's width and
height. One of type 18 is drawn with a cell of an atlas: its byte at 20
numbers the picture, 256 by 256, cut into 8 by 8 cells of 32 pixels;
its byte at 19 the cell, 0 to 63, across then down. Its coordinates run
past 1 to repeat the cell, as a row of windows along a wall (to 1,000 on
a few faces) *(inferred)*. Drawn so, every model on the CD looks as it
should: windows, signs and roofs where they go, a car's paint. On the
CD, every type 13 face's number and type 18 face's picture is one of
`SIM3D.BMP`'s 171; the atlases they name are its pictures 2, 39, 40 and
84, and 20, which is 1 by 256 *(confirmed)*. The 328 faces that name
picture 20 aren't understood. The billboards (type 2) name 128 by 128
pictures, trees and fire; the translucent faces (type 11) pictures of
256 by 1.

Flat faces use colours 0 and 249, which the palette leaves green, as
often as any other: they're colours the game puts in itself, the car's
paint and the like *(inferred)*.

## In Reluva

`MaxFile` (`src/engines/sparkal/formats/max.cpp`) reads a file: the
palette, and each model in the table, its names, number, radius, points
and faces, each face's fields kept as they are. It checks that every
model and face ends where its length says, and that a face's points are
the model's. The table by number isn't read: each model's own number is
the same.

- **The data viewer's second page** draws each model of every file in
  `geo\`, turned (Left, Right) and tilted, farthest faces first: flat
  and gradient faces in their palette colour, types 13 and 18 with their
  textures (T for grey instead), the rest grey; each lit by how squarely
  it faces the viewer; W draws wires instead. The textures are spread
  across the screen, not in depth, so they bend a little on faces seen
  at a slant, and colour 0 of a texture is left see-through. Its x, y and z are drawn as right, up and toward the
  viewer, which may show the models mirrored.
- **`reluva-tool sparkal models <file.MAX>`** gives each model's number,
  names, points and faces, and the file's faces by type.

## Sources and checks

- **Where the facts come from:** the layout from the CD's three files,
  read with a script: every model and every face ends where its length
  says, and the first entry's sums are those of the others. The sizes
  of the directory, palette and table entries also from the program's
  loader (`0x4b16c0` to `0x4b1a0d`). What the types are from Cahoots
  Malone's notes on SimCopter's meshes, "Maxis Mesh Format"
  ([github.com/CahootsMalone/maxis-mesh-stuff](https://github.com/CahootsMalone/maxis-mesh-stuff/blob/master/Info/Maxis-Mesh-Format.md),
  read December 2026): a guide to the fields, each checked against the
  CD's files, its words and names not used *(published)*.
- **How it was checked:** all three files read by `reluva-tool sparkal
  models` and drawn by the viewer (a car, a plane and the buildings
  looked as they should, with their textures); `sparkal.unit.max` reads a file built in the
  test and refuses damaged ones (a wrong header or length, a face on
  point 0 or past the model's points, a face of the wrong length, a
  model past the end).

## Open questions

- The faces' flags, their numbers at 12 and 14, and how each type is
  drawn.
- The bytes at 112 of a model, and its first point.
- Which way the z axis runs, so whether the viewer's models are mirrored.
- What the faces naming picture 20 as their atlas draw, and how
  billboards, translucent faces and gradients use their pictures.
