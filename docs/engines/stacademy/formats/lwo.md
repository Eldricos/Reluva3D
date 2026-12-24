# Star Trek: Starfleet Academy: models (`.LWO`, `.LWB`)

> **Status:** decoded · **Code:** `src/engines/stacademy/formats/models.h` · **Checked on:** English 1.00, all 2,270 files · **Confidence:** published unless marked

## Overview

The parts of the ships, stations, planets and rocks: LightWave 3D's models
as LightWave 5 saves them, in an `OBJ` folder beside the
[scenes](lws.md) that put them together. `SHIELD.LWB` is a ship's shield,
as a model of the same kind.

## Layout

An IFF file, big-endian: `FORM`, the length, `LWOB`, then chunks.

| Chunk | Data |
|---|---|
| `PNTS` | Points: X (right), Y (up), Z (away), a float each |
| `SRFS` | The surfaces' names, each ending in a NUL and filled to an even size |
| `POLS` | Polygons: how many corners, the points, and the surface from 1, a word each |
| `SURF` | A surface: its name, then parts, each a name, a word of length and data |

A polygon of one or two corners is a point or a line. Its corners go
clockwise, seen from its front. Of a surface's parts, those read:

| Part | Data |
|---|---|
| `COLR` | Red, green, blue, 0 |
| `FLAG` | 4 smooth, 0x100 seen from both sides |
| `DIFF`, `LUMI`, `TRAN` | How much light it gives back, gives, lets through, of 256; `VDIF`, `VLUM`, `VTRN` the same as floats |
| `CTEX` | A picture for its colour; how it's laid on: `Planar`, `Cylindrical` or `Spherical Image Map` |
| `TIMG` | The picture |
| `TFLG` | 1, 2 or 4 for the axis X, Y or Z, among others |
| `TSIZ`, `TCTR` | How large one copy of the picture is, and its middle |

`DTEX`, `LTEX` and `STEX` start pictures for other things than the
colour, whose parts are passed over.

A picture's name is where it was on the artist's disk
(`C:\SFA\SHIPS\AST6\TEXTURE\Ast6.pcx`). The game's is the `.PCX` of the
same name in the `TEXTURE` folder beside the scene, or beside the folder the
scene is in *(inferred)*.

## In Reluva

`readModel`, `textureCoordinates`, and `loadObjectModel`
(`src/engines/stacademy/game/object_model.h`), which puts a whole object
together. The viewer's Objects page draws them. LightWave's noise, `CTEX`
of two surfaces, isn't drawn.

## Sources and checks

- **Where the facts come from:** NewTek's published description of the
  format, and the files.
- **How it was checked:** every file read to its end. Ships were looked at:
  the hull's lettering reads the right way, each part in its place.

## Open questions

- 16 galaxies, the `MIMK` ship and three pictures of `HLK2`'s are without
  pictures: the archives don't have the ones they name.
