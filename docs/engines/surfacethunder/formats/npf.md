# Battleship: Surface Thunder: models (`.npf`)

> **Status:** partial · **Code:** `src/engines/surfacethunder/formats/model.cpp` · **Checked on:** the English 1.0 release: `Objects.mgf`'s 422 `.npf`, every one read · **Confidence:** from the code unless marked

## Overview

`Objects.mgf` ([mgf.md](mgf.md)) holds the game's 3D models: ships,
aircraft, buildings, scenery, the sky and the pick-ups. A model is a
list of objects, each a set of triangles, followed by its materials,
each with an 8-bit texture ([mgp.md](mgp.md#the-models-textures)). The
models were made in 3ds Max: each names the `.ASE` export it was made
from. The loader is at 0x458e10; it reads the file through the
archive's own file functions (0x4666bf reads, 0x466feb seeks).

## Layout

All numbers little-endian; floats are 32-bit. Positions are y up, in
the game's own units: `Battleship3`'s hull is 2.7 long.

### The header

0x200 bytes:

| Offset | Size | Field |
|---|---|---|
| 0x000 | 4 | Version: 4 in every file. A 3 is made a 4 as it's read and its objects changed by 0x459300 (0x458ea7); no file has one |
| 0x004 | 4 | 0x3c0, checked (0x458ecb) |
| 0x008 | 4 | 0 |
| 0x00c | 256 | The `.ASE` file it was made from, a path |
| 0x10c | 4 | How many objects |
| 0x110 | 4 | How many materials |
| 0x114 | 12 | The least corner of a box round the whole model |
| 0x120 | 12 | The greatest |
| 0x1ac | 4 | An object's number, which the loader turns into a pointer to it (0x459130); what it's for isn't known |

The rest is 0 in the files, or values the game writes over as it
loads, such as its flags at 0x184 and its lists' pointers at 0x188 and
0x18c.

### The objects

From 0x200, 0x100 bytes each:

| Offset | Size | Field |
|---|---|---|
| 0x00 | 2 | Its number; the loader writes its place in the list over it (0x458f85) |
| 0x02 | 46 | Its name, as 3ds Max had it: `ship`, `FrontTurret`, `prop1`, `hitlocs` |
| 0x30 | 4 | How many faces |
| 0x34 | 4 | How many vertices |
| 0x38 | 4 | How many texture corners; with 0, the loader reads none (0x459042) |
| 0x44 | 4 | Where its faces are in the file |
| 0x48 | 4 | Its vertices |
| 0x4c | 4 | Its faces' corners |
| 0x50 | 4 | Its texture corners |
| 0x54 | 4 | Its faces' texture corners |
| 0x64 | 12 | The least corner of a box round it |
| 0x70 | 12 | The greatest |
| 0xa4 | 4 | Flags (below) |
| 0xbc | 4 | 0 in most; 1 in turrets, and other values in others: what it's for to the game *(inferred)* |
| 0xc0 | 16 | Four objects by number, -1 for none, which the loader turns into pointers (0x4590b2): the third is the next in the list and the fourth the one before *(inferred)* |
| 0xd0 | 12 | Where the object sits in the model; only set with flag 0x800 |

The flags the loader looks at:

| Bit | What |
|---|---|
| 0x800 | It has a place at 0xd0: the turrets, the propellers *(inferred)* |
| 0x84000 | It has no data: the loader reads none (0x458f7b) |

The others in the files are 0x20, 0x40, 0x2000, 0x4000000, 0x8000000,
0x40000000 and 0x80000000. Objects with no faces, such as `hitlocs`, are points only:
`hitlocs` is where shots hit *(guessed)*.

### An object's data

Each at its own offset, read in this order (from 0x458faf):

| What | Each | Fields |
|---|---|---|
| Faces | 0x40 bytes | +0x00 how many corners, 3 in every file; +0x04 0 or 0x200, what for isn't known; +0x08 the material's number; +0x0c where its corners start in the corner list, in bytes; +0x10 where its texture corners start in theirs, in bytes, used with a textured material (0x459231); +0x14 its normal |
| Vertices | 0x40 bytes | +0x00 its position; +0x30 its normal |
| Corners | 12 bytes a face | Three vertex numbers |
| Texture corners | 8 bytes | u and v, in texels of the face's texture times 65536: so divided, they run 0 to 1 *(inferred)* |
| Faces' texture corners | 12 bytes a face | Three texture corner numbers |

An object's vertices are its own: those of an object with a place at
0xd0 are round that place, and the turrets sit on the deck once it's
added, as the models drawn show *(inferred)*.

### The table

Where the last object's data ends, 0x10000 bytes: 0x8000 colours,
RGB555, which the loader keeps (0x459164), changes to RGB565 for a
screen that wants it (0x45c8e4) and gives every texture (0x45c92e). It's
not the textures' palettes at shades of light; how it's laid out isn't
known.

### The materials

After the table, 16 bytes each, with a texture after each one that has
flag 0x400 (read by 0x459390 and 0x44f790):

| Offset | Size | Field |
|---|---|---|
| 0x0 | 4 | Flags (below) |
| 0x4 | 4 | Its texture, as the game runs (0x4593d8); the files have values left over from the program that made them |
| 0x8 | 8 | 0 |

| Bit | What |
|---|---|
| 0x400 | A texture follows (0x4593c1): all but 3 materials |
| 0x800 | Changes how faces are drawn (0x45e669) |
| 0x1000 | Index 0 is see-through: the propellers' and bubbles' textures have it round them *(inferred)* |
| 0x10000 | Changes how faces are drawn (0x45e679): added to what's behind, as `AdditiveSky`'s name says *(guessed)* |

The others in the files are 0x4, 0x8, 0x10, 0x20, 0x40 and 0x200. The game also sets 0x2
on a material when it's loaded one way (0x4591d7).

`Tiki2.npf` ends with 64 bytes after its last texture, mostly 0xcd,
which the loader never reaches: what a debug build's heap fills memory
with *(inferred)*.

## In Reluva

`parseModel` (`src/engines/surfacethunder/formats/model.h`) reads a
model, with its textures. The data viewer's *Models* page draws each
one textured, by the shared software rasteriser, the y-up positions
turned z-up; a, d, w and s turn it and + and - zoom.

```bash
reluva-tool surfacethunder page <install> models <out.png>
reluva-tool surfacethunder decode <install>
```

## Sources and checks

- **Where the facts come from:** the program's loader at 0x458e10, its
  materials' at 0x459390 and the drawing code's look at the flags at
  0x45e660; the files compared.
- **How it was checked:** every model read, the last of each ending
  where its last texture does but `Tiki2`'s; ships, aircraft,
  buildings and the sky drawn by the viewer and looked at; the
  game-files test's `readers` step; the unit test
  `surfacethunder.unit.model`. The drawing wasn't compared with the
  game's.

## Open questions

- How the table is laid out, and what the game shades with it.
- What the faces' 0x200, the objects' other flags and their value at
  0xbc mean.
- What the materials' other flags do, 0x800 among them.
