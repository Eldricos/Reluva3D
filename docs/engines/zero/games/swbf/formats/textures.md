# Star Wars Battlefront: textures (`tex_`)

> **Status:** partial · **Code:** none yet · **Checked on:** English 1.0, every texture but the fonts' · **Confidence:** confirmed unless marked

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

It starts with the format, 4 bytes, by Direct3D 9's own numbers:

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

## In Reluva

Not read yet: [phase 4](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** the files. The formats' numbers are
  Direct3D 9's `D3DFORMAT` *(published)*.
- **How it was checked:** the formats counted in every file, nested levels
  included. No pixels have been decoded yet.

## Open questions

- The rest of a format's `INFO`, and how its mip levels and a cube's faces
  are laid out.
