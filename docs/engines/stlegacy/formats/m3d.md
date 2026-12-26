# Star Trek: Legacy: models (`.m3d`)

> **Status:** partial · **Code:** `src/engines/stlegacy/formats/m3d.cpp` · **Checked on:** 1.0, 1.1 and 1.2, all 308 models and 895 chunk files · **Confidence:** from the code; every layout confirmed by reading every file to its end, unless marked

## Overview

The game's models, in `M3D/`, are Mad3D's: a tree of nodes, each with a
transform, some holding a mesh, a light, a sprite node or a particle
emitter, with lighting materials and animation channels. A model is
opened by its bare name with `.M3D` added when it has no `.` (0x56f200),
through the file system's search
([where files are found](../systems/game-files.md#where-the-program-finds-a-file)).
An object's model is its definition's `baseName`, else the definition's
own name (0x4c886f; scaled by `scaleM3D`). `M3D/chunks/` holds the chunk
database: the pieces ships break into, a material file `<name>.m3d`
(0x55759d) and geometry files `<name><n>.m3d` (0x558f44), one picked at
random (0x62eaf0). Their names are a model's and one of its nodes'
(`b_ent_cube` and `root`: `b_ent_cube_root`) *(inferred from the
names)*.

## Layout

Little-endian. A string is a `u16` length and that many Latin-1 bytes,
with no NUL. Every file starts with a 10-byte magic and a `float`
version (0x58e5a0): `StarTrekDB`, `Storm3D_SW` or `Mad3D_SW` and two
NULs. The loader refuses a version below 1.4 ("too old", 0x6d9470) or
above 2.06 ("too new", 0x6d9448). The fields below are each read from
the version shown on.

### The top

In `Legacy.exe`: 0x58fd60.

| Field | From |
|---|---|
| `u16` n, n old texture materials (0x58f230): name, file, a `u32`, three bytes | before 1.7 only |
| `u16` n, n lighting materials (0x58e820) | |
| `u16` n, n nodes (0x58f3d0) | |
| `u16` n, n animation channels (0x58fa30) | |
| `u32`: the next free node id | 1.96 |
| `u16` n, n animation references (0x58ea60): a byte type, node, channel, and a `u32` from 1.8 | 1.6 |

A lighting material: a name, ambient, diffuse and specular colours (3
`float`s each), a power, a model (a byte, less 1 to 1.4; a `u32` from
1.99) and flags (a byte from 1.9, a `u32` from 1.99). What the model and
the flags do isn't traced.

### Nodes

In `Legacy.exe`: 0x58f3d0. From 1.96 a node is its name, a `u32` id, a `u16` type and its parent's
id (0 for none); before, its type, its name and its parent's name. Then
its transform, 12 `float`s: three axis rows, then the position (axes
that aren't orthonormal are made so, with a warning, 0x58f0f0). Then by
its type (the jump table at 0x58f7dc):

| Type | What | Then | In the install |
|---|---|---|---|
| 1 | a mesh | the mesh (0x587420) | 1,690 |
| 2 | a light | a byte sub-type, a colour, two `float`s | none |
| 3 | a sprite node | after 1.99 a string of parameters (`lintensity_`, `lcolor_`, `lpattern_`, 0x58b560) | 2,069 |
| 12 | a particle emitter | the emitter's name in the sprite tables (0x58e7a0) | 385 |
| 0, 4 to 11 | a node | nothing; one named `geometry` controls the levels of detail (0x576370) | 7,662 |

A sprite node shows the sprite table's sprite node named by its own name
to its first `_`, by `strtok` (0x58b589): `whitestrobe_2` shows
`whitestrobe` ([spr.md](spr.md)). The levels of detail are the `lod<n>`
nodes under `geometry`; the hardpoints, the children of the node named
`hardpoints` (0x6d9848).

### Meshes

In `Legacy.exe`: 0x587420.

| Field | From |
|---|---|
| a string: the old texture | before 1.94 |
| `u32` flags: 0x10 normals stored, 0x02 tangents stored, 0x04 before 1.94 the material `self_illuminating` (0x5879b3) | 1.93 |
| old textures: a count (`u32` from 1.93, else 1), each a name (from 1.7, else the first string) and a `u32` from 1.93; then from 1.92 a string not traced | before 1.94 |
| `u16`, 0 in every file | 1.91 |
| `u16` counts: positions; normals (from 2.02, else as many as positions); texture coordinates; face groups | |
| the positions (3 `float`s); the normals if flags has 0x10 (the loader negates them before 2.03); the coordinates (2 `float`s) | |
| the face groups | |
| a byte: 1 in all but 76 meshes, not traced | |
| `u16` n and n `u16`s, not traced | before 2.01 |

### Face groups

In `Legacy.exe`: 0x56c9f0.

| Field | From |
|---|---|
| `u16` faces | |
| the lighting material's name (not in chunk geometry) | |
| textures (0x56aa40: a name and `u32` flags): a `u32` count before 1.99; then 4, and 5 from 2.0: diffuse, normal, specular, detail and glow (the writer at 0x56aad0) | 1.94 |
| the effect: `default`, `alpha`, `additive` and the like; then from 2.05 a string, empty in every file | 1.94 |
| each face's 3 corners, a position and a coordinate index (`u16`s) | before 1.97 |
| each face's 3 indices into the group's vertices (`u32` from 2.06, else `u16`), a `u32` vertex count, and each vertex's indices: position and coordinate to 2.02, then position, normal and coordinate | 1.97 |
| a tangent frame, 6 `float`s a vertex, if the mesh's flags have 0x02 | 1.97 |
| a BSP tree (0x553520): a box (2 vectors); from 1.993 a `u32` n and n 8-byte nodes, else two lists of `u32`s; a `u32` n and n `u16` faces; an `i16` root | after 1.991 |

The order of a vertex's three indices was found from the files: over
every group of 2.02 on, the first is always below the positions' count,
the second the normals', the third the coordinates', and no other order
fits *(confirmed)*.

### Animation channels

In `Legacy.exe`: 0x58fa30. A name, a `u32` id from 1.96, a `u16` key count, a length (seconds), a
byte kind and a byte "has times". The loader reads kinds 1 to 3 and
above 5 as 0 (0x58fae5): 0 is a 3 by 4 matrix a key, 4 a vector, 5 a
number. Then the keys, and with times a `float` each. Every channel in
the install is a matrix's, with no times. The animation references are
all of type 4: a sprite table's animation moving a node's texture, the
only kind the loader takes (0x6d9588).

### Chunk files

- **A material file** (0x557580): the header, a `u32` n and n materials
  (0x56bcb0: a name, the 4 or 5 textures, the effect, and from 2.05 a
  string), then a `u32` not traced (1, 2 or 3).
- **A geometry file** (0x558ea0): the header; two vectors each with 4
  bytes the loader keeps as they are (0x5590fe; they read as `float`s
  like a sphere's radius, not traced); a `u32` n, and n chunks (0x558e20):
  a `u32` (not 0 in 287: the chunk then takes more from elsewhere,
  0x558e68), a mesh with no material names in its groups, and a `u32` a
  group: its material, -1 for the program's default (0x556556), else an
  index into the materials the loader is given (0x55657a). 75 of the
  install's indices are past their own material file's: whose list it
  indexes isn't traced.

## In Reluva

- `stlegacy::readM3d` and `stlegacy::readM3dChunkFile`
  (`src/engines/stlegacy/formats/m3d.h`) read a model and a chunk file
  as above, every byte: a file cut short or with bytes left over is an
  error. The BSP trees' nodes and face lists and the strings and numbers
  not traced are passed over and counted (`opaqueBytes`); indices past
  what they index are counted (`badIndices`, 0 in the install).
- `stlegacy::GameFiles::findModel` and `findTexture` find a model and a
  texture as the program does
  ([game-files.md](../systems/game-files.md#reading-the-games-data)).
- `reluva-tool stlegacy models <game folder>` reads every model and chunk
  file, a line each with its counts and a checksum; checks every texture
  they name, every sprite node and emitter against the sprite tables,
  every animation reference, each chunk set's name, and each object
  definition's model; then summaries. `reluva-tool stlegacy models <game
  folder> <model>` shows a model's node tree, meshes and textures, or a
  chunk file's chunks.
- The data viewer's Models and Chunks pages draw them, each face group
  with its diffuse texture, not as the game's effects do
  ([viewer.md](../systems/viewer.md#models)).
- Not done yet: the BSP trees, the game's own drawing of a model.

### Unsupported

- **8 models of versions 1.0 and 1.2**, below 1.4: `Mgalaxy`, `Mgate`,
  `Mplasma`, `Mstars`, `Wshldinv`, `Wtetrion`, `Wuitrbm` and `Wviracod`.
  The program refuses them too.
- **3 models**, `Master.M3D`, `Master8.M3D` and `asteroid02.M3D`, the
  same bytes, of version 1.96: after a face group's texture list come 4
  bytes (a `float` 0.3) that the loader doesn't read, so it takes the
  effect's length as 0x999a and reads on past the file's end. Reluva
  reads them as the program does and stops there; the tool lists them as
  cut short. `Master.M3D` is in the asteroid fields' table (0x6bb4f8),
  so the game either fails on it or never gets that far *(guessed)*.

## Sources and checks

- **Where the facts come from:** `Legacy.exe` 1.0's Mad3D stream and
  chunk database, by a linear disassembly, at the addresses above; every
  file read to its end. No community write-up was used.
- **How it was checked:** `reluva-tool stlegacy models` on 1.0, 1.1 and
  1.2 (the same files in each), in the game-files test's `assets` step:

| Version | 1.4 | 1.6 | 1.8 | 1.92 | 1.93 | 1.95 | 1.96 | 1.98 | 1.991 | 1.993 | 2.0 | 2.02 | 2.03 | 2.04 | 2.05 | 2.06 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Files read | 7 | 18 | 10 | 2 | 5 | 1 | 4 | 10 | 1 | 1 | 1 | 13 | 36 | 67 | 251 | 765 |

  297 models read (11,806 nodes, 1,690 meshes, 1,405,491 triangles, 217
  channels, 43 animation references, 2 of whose animations no sprite
  table has; 167 with levels of detail, 168 with hardpoints), 8 refused
  for their version, 3 cut short; 297 chunk material files (253 named
  for a model's node) and 598 geometry files, 10,067 chunks. 1,275
  texture names, 33 not found, in 92 of 7,512 uses. Of the 2,069 sprite
  nodes, 17 name a sprite node no table has; every emitter is in one. Of
  the object definitions no other includes that have a class, 245 have
  a model: 145 of 180 craft, 77 of 96 starbases, none of the weapons'.
  `stlegacy.unit.assets` reads models made for it of versions 1.4 and
  2.06 (normals, tangents, sprite nodes, channels, references), chunk
  files of both kinds, and refuses the cases above.
- The meanings marked not traced above are unknown, read as their
  bytes ([UNCONFIRMED.md](../UNCONFIRMED.md#inferred)).
