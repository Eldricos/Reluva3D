# Star Wars Battlefront: models (`modl`, `skel`, `gmod`)

> **Status:** partial · **Code:** `src/engines/zero/formats/models.cpp`, `src/engines/zero/render/assets.cpp` · **Checked on:** English 1.0, all 1,677 models and 1,333 skeletons · **Confidence:** confirmed unless marked

## Overview

A model is a list of segments, each a triangle strip of one material. Its
skeleton is a chunk of its own with the same name; even a crate has one
bone. Distances are metres *(inferred)*, y is up, and a character faces
along z with its right hand towards -x. Fronts are counter-clockwise.

## Layout

### A skeleton (`skel`)

| Chunk | Holds |
|---|---|
| `INFO` | The model's name, ending in 0, and how many bones |
| `NAME` | The bones' names, each ending in 0 |
| `PRNT` | Each one's parent's name; empty for the root |
| `XFRM` | Each one's place against its parent's, 48 bytes |

A place is 12 floats: three rows of a turn, then a move. A point is a row,
multiplied from the left. In 95 skeletons a bone comes before its parent.

### A model (`modl`)

| Chunk | Holds |
|---|---|
| `NAME` | Its name. One ending in `LOWD` is a copy for the distance, with the skeleton of the model it's of |
| `INFO` | 68 bytes: two boxes (6 floats each, from offset 12 and 36), of the vertices as stored and of the model at rest; the rest isn't known |
| `segm` | A segment, below |
| `shdw` | The shape that casts its shadow *(inferred)*; not read |
| `SPHR` | A sphere round it: a centre and a radius |

### A segment (`segm`)

| Chunk | Holds |
|---|---|
| `INFO` | 5 (Direct3D's triangle strip), how many vertices, how many triangles |
| `MTRL` | The material's [flags](#a-materials-flags), and in some two more numbers |
| `RTYP` | The kind of shading: `Normal`, `Bump`, `Scroll`, `Specmap`, `Refraction`, `Detail`, `glow` |
| `TNAM` | A texture: its place (4 bytes), then its name. 0 is the picture itself, 1 a bump map or a detail |
| `IBUF` | How many indexes, then the strip, 2 bytes each |
| `VBUF` | The vertices, in two to four layouts, for the program to choose from *(inferred)* |
| `BNAM` | A segment that doesn't bend: the bone it's fixed to |
| `SKIN`, `BMAP` | One that bends: its vertices' bones again, and which of the skeleton's bones it goes by, a byte each after their count |

A `VBUF` starts with how many vertices, a vertex's size, and what it
holds, by these bits, in this order:

| Bit | Size | What |
|---|---|---|
| 0x2 | 12 | Position |
| 0x8 | 8 | The weights of its first two bones; the third's is what's left |
| 0x4 | 4 | Its three bones, places in `BMAP`: the third first |
| 0x20 | 12 | Normal |
| 0x40 | 24 | Two tangents, for bump maps: the ways the picture's u and v go |
| 0x80 | 4 | A tint, which its picture is multiplied by: blue, green, red, alpha |
| 0x100 | 4 | The light on it, worked out beforehand, in the same order |
| 0x200 | 8 | Texture coordinates |

With any of 0xf000 the numbers are packed into fewer bits. Every segment
has a plain buffer with no tangents too, which is the one Reluva reads.

### Which space the vertices are in

- **Fixed to a bone** (`BNAM`): the bone's.
- **Bending, a bone each** (no weights; 302 segments): that bone's.
- **Bending, by weights** (8 segments): the model's, at rest.

### A material's flags

Told from what each is found on, and from how it looks drawn:

| Bit | Meaning |
|---|---|
| 0x1 | Lit; without it, a sky or an effect *(inferred)* |
| 0x2 | Cut out, and seen from both sides: leaves, banners, gratings *(inferred)* |
| 0x4 | See-through, by the picture's alpha *(inferred)* |
| 0x20 | It shines ([drawing.md](../systems/drawing.md#kinds-of-shading)) |
| 0x40 | Its vertices have light worked out beforehand: set exactly when they do |
| 0x80 | Added to what's behind it: flashes, lightning, holograms *(inferred)* |
| 0x100, 0x200, 0x400, 0x4000 | Set with `glow`, `Detail`, `Scroll`, `Refraction` |

0x8, 0x10, 0x10000 and 0x20000 aren't known.

Two more numbers follow in some materials. With 0x20 they're how sharp the
shine is, and its colour (blue in the lowest byte). With 0x400 they're how
far the picture moves in a second along u and v, as floats. With 0x200 they
aren't known.

### Levels of detail (`gmod`)

A name, 8 bytes (`INFO`), and up to four models, each with a count: `LOD0`,
`LOD1`, `LOD2` and `LOWD`. The program fills those that are missing with
the others (0x442ff0). `LOWD`, whose model's name ends in `LOWD`, is what the
far scene draws *(inferred)*: a tree's has its crown, which the others lack.

## In Reluva

`readModel` and `readSkeleton` read them, and `Assets` uploads and draws
them, as [drawing.md](../systems/drawing.md) says: the full model near by,
and the `LOWD` one, if there is one, in the far scene. It doesn't read the
tangents: it works them out from the picture's coordinates, by the pixel.

## Sources and checks

- **Where the facts come from:** the files.
- **How it was checked:** `reluva-tool zero open` reads every model and
  skeleton; every index is within its buffer, every bone within its map.
  - **The spaces:** the models' second box says. Of 41 rigid models whose
    bones stand elsewhere than the origin, it's the box of the vertices
    moved by their bones for 32, and of the vertices as stored for 1 that
    fits both. For the rest it's larger than either. Of 86 that bend by a
    bone each, it fits 56 the same way.
  - **The winding:** of 58,629 triangles, 58,595 face the way their
    normals do.
  - **The tangents:** in 122 segments with a bump map, the first goes the
    way u grows and the second the way v does, for more than 98% of 21,000
    triangles.
  - **Tint and light:** the shaders' bytecode adds one to the ambient light
    and multiplies by the other.
  - The unit tests are in `zero.unit.models`.

## Open questions

- The flags not known, and the two numbers of `Detail` materials.
- The rest of `INFO`, and `NODE`, `MNAM` and `shdw`.
- `gmod`'s numbers, and from how far the program draws `LOD1` and `LOD2`.
