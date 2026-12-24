# Star Wars Battlefront: terrain (`tern`)

> **Status:** partial · **Code:** `src/engines/zero/formats/terrain.cpp`, `src/engines/zero/render/map_scene.cpp` · **Checked on:** English 1.0, all 21 maps · **Confidence:** confirmed unless marked

## Overview

A map's ground: 256 × 256 cells, in 32 × 32 patches of 8 × 8, with up to
three textures a patch and light worked out beforehand; and its water.

## Layout

| Chunk | Holds |
|---|---|
| `NAME` | Its name |
| `INFO` | 28 bytes, below |
| `LTEX` | The textures' names, 16, some empty |
| `DTLX` | A picture laid over them all near by *(inferred)*; not drawn |
| `DTEX` | Decals' textures *(inferred)*; not read |
| `SCAL` | How far each texture goes before it repeats, a float each *(inferred)* |
| `AXIS` | A byte for each texture, 0 but for 9 of them: which way it's laid *(inferred)*; not read |
| `PCHS` | The patches |
| `LOWR` | A coarser copy *(inferred)*; not read |
| `WATR` | [Water](#water-watr), in five maps and their variants |
| `ROTN`, `HGT8`, `HEXP`, `FOLG`, `LUMI`, `CUTS` | Not worked out |

`INFO` starts with floats: a cell's size (8, or 40 on `bes1` and `kam1`),
a step of height, the lowest and the highest. Then 2 bytes each: 256
cells, 8 to a patch, 16, and how many textures.

### A patch

`PCHS` starts with `COMN`, whose `IBUF` is the triangle strip most patches
use. Then come 1,024 `PTCH`, along x first:

| Chunk | Holds |
|---|---|
| `INFO` | How many textures, which (a byte each), then its lowest and highest in steps (2 bytes each), and 2 bytes not known |
| `VBUF`, flags 0x5122 | Its vertices packed, 16 bytes each |
| `VBUF`, flags 0x122 | The same, 28 bytes: position, normal, colour |
| `IBUF` | In the 48 patches with holes: their own strip |
| `VBUF`, flags 0x82, and `IBUF` | The part with a third texture, again; not needed |

There are 81 vertices, along x first; a patch with holes has more. A
position's height is the world's. Its x and z are from the patch's corner,
which is at -128 cells plus the patches before it, **and one cell more
along z**.

- **The light** is the colour (blue, green, red). 128 is full: it has to
  be doubled.
- **How much of each texture:** with one texture, all of it. Else the last
  byte of a packed vertex is the first texture's share, and the last byte of
  its normal (offset 11) the second's, of 255. A third has what's left.

### Water (`WATR`)

| Chunk | Holds |
|---|---|
| `INFO` | How many cells across (4 bytes), 2, a cell's size and half the whole's, twice, as floats; 4 bytes more |
| `LAYR` | The texture's name, 10 (4 bytes), then floats: its height, how it moves (2) and how it's tiled (2) *(inferred)*; and its colour, blue first |
| `WMAP` | 4 bits a cell, along x first, the low half first: not 0 where there's water |
| `CPAT` | Not worked out |

## In Reluva

`readTerrain` reads it. `MapScene` draws each patch's first texture, then
the others over it by their share. The water lies still.

## Sources and checks

- **Where the facts come from:** the files.
- **How it was checked:**
  - **The patches' order:** all 9,387 edges compared between neighbours
    have the same heights on both sides.
  - **The shares:** where a patch meets one of a single texture, all
    11,511 vertices compared have all of that texture. The third buffer has the
    third's share as reckoned here.
  - **The cell along z:** Hoth's trenches and hangars cover 99% of the
    holes with it, and half without. On other maps' open ground more
    objects stand on it as well (Tatooine: 106 against 46).
  - **The light:** Hoth's snow averages 128.
  - The unit tests are in `zero.unit.maps`.

## Open questions

- The chunks not worked out, and the 2 bytes of a patch.
- Why there's one cell more along z, and whether the water has it too.
