# Star Wars Battlefront: textures (`tex_`)

> **Status:** decoded · **Code:** `src/engines/zero/formats/textures.cpp` · **Checked on:** English 1.0, every texture · **Confidence:** confirmed unless marked

## Overview

Pictures for models, terrain, effects and the menus, each a chunk of a
[`ucfb` file](ucfb.md). A picture can be there in several formats, for the
program to choose from *(inferred)*.

## Layout

| Chunk | Holds |
|---|---|
| `NAME` | Its name, ending in 0 |
| `INFO` | 8, 12 or 16 bytes: how many formats it's there in, and which *(inferred)* |
| `FMT_`, one or more | A format: its own `INFO`, 16 bytes, and the pixels |

### A format's `INFO`

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | The format, by Direct3D 9's own numbers, below |
| 4 | 2, 2 | Width and height |
| 8 | 2 | Depth: 1, but for a volume |
| 10 | 2 | How many mip levels |
| 12 | 4 | The low byte: 1 a flat picture, 2 a cube, 3 a volume; the rest isn't known |

The counts leave out the fonts' pictures, which are A4R4G4B4:

| Number | Format | Count |
|---|---|---|
| 21 | A8R8G8B8 | 401 |
| 23 | R5G6B5 | 1,203 |
| 25 | A1R5G5B5 | 27 |
| 26 | A4R4G4B4 | 830 |
| 50 | L8 | 44 |
| 51 | A8L8 | 319 |
| 60 | V8U8, a bump map | 129 |
| `DXT1` | DXT1 | 1,163 |
| `DXT3` | DXT3 | 930 |

### The pixels

After a format's `INFO` come its faces, a `FACE` each: one, or a cube's
six. A `FACE` holds a `LVL_` for each mip level, the largest first, each
with an `INFO` (its number and its size in bytes, 4 bytes each) and a
`BODY`, the pixels. Rows go from the top, with nothing between them. There
are three cubes, and one volume (32 × 32 × 32), whose layers follow one
another.

Two DXT3 pictures have a small mip level with half its blocks.

## In Reluva

`readTexture` reads a texture, and `decodeTexture` makes one of its mip
levels RGBA. `bestImage` picks the format that keeps the most colour.

## Sources and checks

- **Where the facts come from:** the files. The formats' numbers and
  layouts are Direct3D 9's *(published)*.
- **How it was checked:** every mip level's size is what its format, width
  and height make it, but for the two above. `reluva-tool zero open`
  decodes all 32,592 mip levels, the fonts' included. The unit tests
  (`zero.unit.textures`) have a pixel of each format.

## Open questions

- The rest of the last field of a format's `INFO`.
- How the program chooses among the formats.
