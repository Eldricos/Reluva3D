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
| 0x184 | 4 | Flags for the whole model, added to each object's as it's drawn (0x4597fa; below) |
| 0x1ac | 4 | The first object of the drawing's list, which the loader turns into a pointer (0x459130); the list goes on by each object's links (0x4618d8) |

The rest is 0 in the files, or values the game writes as it loads,
such as its lists' pointers at 0x188 and 0x18c and a tree's root at
0x1a0.

The model's flags:

| Bit | What |
|---|---|
| 0x2 | In every file. With the software renderer and its sorting on (0xbb3a14 bit 0x8), the model's triangles are gathered and drawn back to front (0x45a870, 0x45aa37) |
| 0x8 | A tree follows the data, read by 0x461440 (0x4592a7): `Tiki2` only |
| 0x200 | With the software renderer, triangles are cut smaller before drawing (0x4599e4, 0x457eb0): the `Te-`, `Tr-` and `WL-` terrain's, not the `Ar-`, against the textures' bending *(inferred)* |
| 0x800 | Set by the loader when an object has 0x800 (0x458f4b) |
| 0x10000 | Drawn by walking the tree (0x4595ac): `Tiki2` only |
| 0x20000 | Never left out by the whole model's box being out of sight (0x4594d7): 104 terrain tiles and `DeadRegularTurret` |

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
| 0xbc | 4 | What the game uses it for, bits (below) |
| 0xc0 | 16 | Four objects by number, -1 for none, which the loader turns into pointers (0x4590b2): its parent (0x459af9), one not known, the next in the drawing's list and the one before (0x4618d8). The first two are -1 in every file |
| 0xd0 | 12 | Where the object sits in the model; only set with flag 0x800 |

The flags, read by the loader and the drawing of an object (0x4597a0):

| Bit | What |
|---|---|
| 0x20 | It is drawn (0x4597c8). The game turns it on and off to step through frames, as for the animals (0x41c410) |
| 0x40 | Not read: it's on animation frames (`dolphinjump`, `orca`, the flags' frames), most without 0x20 |
| 0x800 | It has a place of its own at 0xd0 and turns by its angles at +0x24 to +0x2c, under its parent (0x461910, 0x459ae0) |
| 0x2000 | Its faces are drawn with material +0xa0 plus the frame at +0x40, a texture animation (0x4599f6): fire, flames, sights and shadows |
| 0x84000 | It has no data: the loader reads none (0x458f7b) |
| 0x4000000 | It turns to aim at a point (0x4588a0, called from 0x40c959): the turrets' guns and `nessie`'s head |
| 0x8000000 | Drawn only while the game's flag 0x100 is set (0x4597db): the `hitloc` objects |
| 0x40000000 | Lit once a face (0x4599a2) |
| 0x80000000 | Lit at each corner, smoothly (0x4599b4) |

Objects with no faces, such as `hitlocs`, are points only.

The word at 0xbc, by bits:

| Bit | What |
|---|---|
| 0x1 | A weapon's mount: counted, and found, by 0x437b50 and 0x437ba0 |
| 0x2 | Where shots hit: 0x437a60 takes the first such object's corner nearest a point |
| 0x4 | It spins, 5° a step about +0x28 (0x41c3cd): propellers, radars, dishes |
| 0x80 | It swings, +0x24 set from a value (0x437c71): doors, flippers |
| 0x8, 0x10, 0x20, 0x40 | With 0x1, the mount's kind: 0x9 mines, 0x11 depth charges, 0x21 rockets at aircraft, 0x41 flames, by the objects' names *(inferred)* |

### An object's data

Each at its own offset, read in this order (from 0x458faf):

| What | Each | Fields |
|---|---|---|
| Faces | 0x40 bytes | +0x00 how many corners, 3 in every file; +0x04 flags: 0x200 drawn whichever way it faces (below); +0x08 the material's number; +0x0c where its corners start in the corner list, in bytes; +0x10 where its texture corners start in theirs, in bytes, used with a textured material (0x459231); +0x14 0; +0x18 its normal (0x45f94c); +0x34 its own number, in most |
| Vertices | 0x40 bytes | +0x00 its position; +0x30 its normal |
| Corners | 12 bytes a face | Three vertex numbers |
| Texture corners | 8 bytes | u and v, floats, in texels of the face's texture times 65536: so divided, they run 0 to 1 *(inferred)* |
| Faces' texture corners | 12 bytes a face | Three texture corner numbers |

An object's vertices are its own: those of an object with a place at
0xd0 are round that place, and the turrets sit on the deck once it's
added (0x4619dc).

The drawing marks a face 0x200 when it faces the eye, and draws only
those (0x45f99b, 0x45f9c6); a face with 0x200 in the file is never
left out. In the files a face has it exactly when its material has
0x4, which nothing else reads: a two-sided material, as the exporter
had it *(inferred)*.

### The table

Where the last object's data ends, 0x10000 bytes, which the loader
keeps (0x459164) and changes to RGB565 for a screen that wants it
(0x45c8e4): 64 shades of 256 colours, each 4 bytes, two RGB555 words
alike. Shade s of colour i is the model's texture palette's colour i
× s / 64, to within a step of 31, in every file. In 414 files every
texture shares that palette; in `ClassicBB`, `ClassicPT`, `DeadDock`,
`DeadEnemyDock`, `DeadPort`, `DeadShipyard`, `DomeHQ` and
`rechargerFX` some textures have other palettes, which the table
doesn't fit.

Only the software renderer uses it: each texture is given it
(0x45c92e), and each triangle the shade of its light, red's 0 to 255
made 4 to 61 (0x45d660, 0x45ceb6), by which a texel is looked up
(0x4633ae). Its light is the face's, or each corner's, by the object's
flags, or a fixed grey without them (0x456360, 0x45d7a0).

### The materials

After the table, 16 bytes each, with a texture after each one that has
flag 0x400 (read by 0x459390 and 0x44f790):

| Offset | Size | Field |
|---|---|---|
| 0x0 | 4 | Flags (below) |
| 0x4 | 4 | With a texture, the texture as the game runs (0x4593d8), the files having values left over from the program that made them; without, its colour, 0x00RRGGBB (0x465386) |
| 0x8 | 8 | 0 |

| Bit | What |
|---|---|
| 0x400 | A texture follows (0x4593c1): all but 3 materials |
| 0x4 | Its faces have 0x200 (above); not read |
| 0x800 | See-through: with Direct3D blended by the alpha at 0x49457c, 128, and not written to the depth buffer (0x45e669, 0x462808); in software half and half with what's behind (0x464580) |
| 0x1000 | Index 0 is see-through, in software (0x45d02d, 0x464841): the propellers' and bubbles' textures have it round them |
| 0x10000 | Added to what's behind with Direct3D, and not written to the depth buffer (0x45e679, 0x4628e2); in software half and half, as 0x800 (0x464d4e) |

0x8, 0x10, 0x20, 0x40 and 0x200, the others in the files, have no
reader found; 0x200 is only on the three untextured materials, the
flagpoles' of `EnemyFlag`, `FredonianFlag` and `NFFB`. The game sets
0x40 on and off with an object's texture scrolling (0x41bc8d), and 0x2
on a material when it's loaded one way (0x4591d7).

`Tiki2.npf` ends with the 64 bytes of its tree, read by 0x461440: one
leaf (+0x14 is 1, tested at 0x461460) holding object 0 (+0x24). The
rest of it is 0xcd, what a debug build's heap fills memory with
*(inferred)*.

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
  materials' at 0x459390, the drawing of an object (0x4597a0) and the
  two renderers' (Direct3D's 0x45f8c0 and 0x45e150, software's
  0x45dac0 and 0x45cb60), and the game's uses of the objects; the
  files compared, the table against the palettes.
- **How it was checked:** every model read, the last of each ending
  where its last texture does; every face's normal at +0x18 of
  length 1 and +0x14 0; ships, aircraft,
  buildings and the sky drawn by the viewer and looked at; the
  game-files test's `readers` step; the unit test
  `surfacethunder.unit.model`. The drawing wasn't compared with the
  game's.

## Open questions

- The objects' second link, and the materials' 0x8, 0x10, 0x20, 0x40
  and 0x200: nothing found reads them.
