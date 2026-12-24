# Star Wars Battlefront: terrain (`tern`)

> **Status:** partial · **Code:** `src/engines/zero/formats/terrain.cpp`, `src/engines/zero/formats/foliage.cpp` · **Checked on:** English 1.0, all 21 maps · **Confidence:** confirmed unless marked

## Overview

A map's ground: 256 × 256 cells, in 32 × 32 patches of 8 × 8, with up to
three textures a patch and light worked out beforehand; the same again, coarse; its water; and where
plants grow on it.

## Layout

| Chunk | Holds |
|---|---|
| `NAME` | Its name |
| `INFO` | 28 bytes, below |
| `LTEX` | The textures' names, 16, some empty |
| `DTLX` | A picture laid over them all near by ([drawing.md](../systems/drawing.md#ground)) |
| `DTEX` | Decals' textures *(inferred)*; not read |
| `SCAL` | How far each texture goes before it repeats, a float each *(inferred)* |
| `AXIS` | A byte for each texture, 0 but for 9 of them: which way it's laid *(inferred)*; not read |
| `PCHS` | The patches |
| `LOWR`, in `PCHS` | [A coarser copy](#the-coarse-ground-lowr) for the distance |
| `WATR` | [Water](#water-watr), in five maps and their variants |
| `FOLG` | [What grows](#plants-folg-prp_) on each cell |
| `ROTN`, `HGT8`, `HEXP`, `LUMI`, `CUTS` | Not worked out |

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

- **The light** is the colour (blue, green, red). 128 is full: it's
  doubled when drawn, and no other light is added
  ([drawing.md](../systems/drawing.md#ground)).
- **How much of each texture:** with one texture, all of it. Else the last
  byte of a packed vertex is the first texture's share, and the last byte of
  its normal (offset 11) the second's, of 255. A third has what's left.

### Water (`WATR`)

| Chunk | Holds |
|---|---|
| `INFO` | How many cells across (4 bytes), 2, a cell's size and half the whole's, twice, as floats; then a float, how many [units](water.md) go in a cell |
| `LAYR` | A texture's name, 10 (4 bytes), then floats, the first its height. The program skips the rest (0x622eea): its look is in [`fx__`](water.md) |
| `WMAP` | 4 bits a cell, along x first, the low half first: not 0 where there's water |
| `CPAT` | Not worked out |

### The coarse ground (`LOWR`)

Missing on `bes1`, `kam1`, `Rhn1`, `Rhn2` and `yav1`. `INFO` holds how many
patches across, how many cells to a patch's side, the whole's size (2,048),
the lowest and the highest. `PCHS` starts with `COMN`, the strip most
patches use. Then comes an `LPTC` for each patch:

| Chunk | Holds |
|---|---|
| `INFO` | A box round it, 6 floats |
| `IBUF` | In some, a strip of its own |
| `VBUF`, flags 0x1002 | Its vertices packed, 8 bytes each |
| `VBUF`, flags 0x2 | The same as 3 floats, in the world |

Its picture is named by [the sky](sky.md#domeinfo).

### Plants (`FOLG`, `prp_`)

`FOLG` holds 512, then 4 bits for each of 512 x 512 cells of 4 metres,
along x first, the low half first *(inferred)*. Each bit is a layer, which
the map's `prp_` chunk of [settings](worlds.md#settings-sky_-prp_-bnd_)
describes:

| Setting | What |
|---|---|
| `#07a640f6` | A layer, by number, 0 to 3 |
| `SpreadFactor` | Within it: [how thick](../systems/plants.md#where-one-stands-and-its-colour) it grows |
| `Mesh` | Within it: a plant, of which there may be several |
| `File` | A plant's model, its name hashed, and [how far it's seen](../systems/plants.md#how-far-theyre-seen) |
| `#156b70a1` | A [patch](../systems/plants.md) of grass instead: its class's name, hashed, and how far it's seen. A model given with it, `editor_grasspatch`, isn't drawn |
| `#6a6fb399` | The same for a bush *(inferred)* |
| `#2fb31c01` | How often it's the one, next to the others |
| `#82971c71` | Its scale |
| `ColorVariation` | How much darker one may be |
| `Stiffness` | How upright it stands on a slope *(inferred)* |

A plant is turned at random by up to 6.1415 (0x698cf8), nearly a whole turn. Numbers from a seed for
each cell say where, so it's always the same.

`#40b06ff7` holds trees drawn as flat pictures from 28 metres on; it isn't
used yet.

## In Reluva

`readTerrain` reads it, `readFoliageLayers` a `prp_` chunk's layers, and
`placePlants` says what grows where, with random numbers of its own, not
the original's. How it's drawn is in [drawing.md](../systems/drawing.md) and
[plants.md](../systems/plants.md).

## Sources and checks

- **Where the facts come from:** the files; and for what grows, the program,
  at the addresses given.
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
