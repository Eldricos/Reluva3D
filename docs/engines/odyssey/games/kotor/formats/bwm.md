# Knights of the Old Republic: walkmeshes (`.wok`, `.pwk`, `.dwk`)

> **Status:** partial · **Code:** none yet · **Checked on:** US 1.0, all 1,554 walkmeshes in `models.bif`: 1,202 WOK, 196 PWK, 156 DWK · **Confidence:** confirmed unless marked

## Overview

A walkmesh is the ground and the obstacles a creature walks on and
around, as triangles with a surface material each. Three kinds share
one format, `BWM V1.0`, all in `models.bif`:

| Type | Kind | Files | Faces | Named as |
|---|---|---|---|---|
| `wok` (2016) | A room's | 1,202 | 189,588 | Its room's model |
| `pwk` (2053) | A placeable's | 196 | 765 | Its model |
| `dwk` (2052) | A door's | 156 | 976 | Its model with `0`, `1` or `2` added: 52 doors, three each |

- 222 WOK files are empty: the header and nothing else, 136 bytes; their
  room models have no AABB mesh. 74 PWK files have no faces; every DWK
  has some.
- A room's WOK has as many faces as the AABB mesh of its
  [model](mdl.md#aabb-meshes), with the same materials, counted alike in
  all 980 that have faces; they're in the same order in 115. The WOK has
  fewer vertices in 960 of them.
- Moved by the fifth point ([The five points](#the-five-points)) and by
  the room's position in its [layout](lyt.md), the model's AABB mesh
  lies where the WOK does. Each of the 980 rooms has one position in the
  layouts; moved so, the two meshes' boxes agree to 0.01 in 976, and
  every WOK point lies within 0.01 of a model point in 953. So a WOK is
  in the area's own coordinates *(inferred)*.
- The largest are `m18ab_02a` (1,500,636 bytes), `m18ac_01a` (1,438,596)
  and `m18aa_03a` (747,064).

## Layout

### The header

136 bytes. Each part's offset is from the start of the file.

| Offset | Size | Field |
|---|---|---|
| 0 | 8 | `BWM V1.0`, in all |
| 8 | u32 | 1 in every WOK; 0 in every PWK and DWK |
| 12 | 5 x 3 x f32 | Five points ([The five points](#the-five-points)) |
| 72 | u32 | Vertices |
| 76 | u32 | Their offset: 136 |
| 80 | u32 | Faces |
| 84 | u32 | Their offset |
| 88 | u32 | Offset of the faces' materials |
| 92 | u32 | Offset of the faces' normals |
| 96 | u32 | Offset of the faces' distances |
| 100 | u32 | AABB boxes |
| 104 | u32 | Their offset |
| 108 | u32 | 0 in 1,173 WOK and every PWK and DWK; other numbers in 29 WOK: leftovers *(inferred)* |
| 112 | u32 | Adjacency entries |
| 116 | u32 | Their offset |
| 120 | u32 | Edges |
| 124 | u32 | Their offset |
| 128 | u32 | Perimeters |
| 132 | u32 | Their offset |

The parts follow the header in this order, each straight after the last,
the last ending at the end of the file, in all 1,554. PWK and DWK files
have no AABB boxes, adjacency, edges or perimeters: their counts and
offsets are 0.

### The five points

- **WOK**: the first four are (0, 0, 0) in all. The fifth is the
  position of the room model's AABB node, in all 980 with one, and
  (0, 0, 0) in the 222 empty files.
- **DWK**: in all 156, the third is the first plus the fifth, and the
  fourth the second plus the fifth.
- **PWK**: the third and fourth are (0, 0, 0) in all 196.

In doors' walkmeshes the first point lies outside the faces' box in 154
of the 156; the second is set in 52 and outside the box in all 52. In
`dor_lda010` they're one each side of the door, (0.052, -0.558, 0) and
(0.052, 0.887, 0), moved by (-0.052, -0.137, 0). Of the 122 placeables'
with faces, the first lies outside the faces' box in x or y in 93 and
the second in 96. They're the places a creature stands to use the
object, and in doors the third and fourth are the same moved by the
fifth *(guessed)*.

### Vertices

3 x f32 each.

### Faces

3 x u32 each: its vertices, all in range. Edge 0 runs from the first
vertex to the second, edge 1 from the second to the third, edge 2 from
the third to the first.

The walkable faces come first, then the rest, by the `walk` column of
`surfacemat.2da` ([Surface materials](#surface-materials)): in all but
four DWK, `dor_lts051`, `dor_lts052`, `dor_lts101` and `dor_lts102`,
whose material-7 faces come before their material-1 ones.

### Materials, normals and distances

For each face in turn:

- **Material**: u32, a row of `surfacemat.2da`.
- **Normal**: 3 x f32. In every WOK and DWK it's (second - first) x
  (third - first), at unit length, but for 112 faces of no area, in 45
  WOK files, whose normal is (1, 0, 0). In every PWK it's (0, 0, 0).
- **Distance**: f32, -(normal . first vertex), in every WOK and DWK. In
  PWK files 108 of the 765 are 0, 437 are smaller than 1e-20, 179 are
  1,000 or more (such as 2.1e17) and 41 lie between: leftovers
  *(inferred)*.

### AABB boxes

A tree of boxes over the faces, 44 bytes a box, in the 980 WOK files
with faces:

| Offset | Size | Field |
|---|---|---|
| 0 | 6 x f32 | The box: least x, y, z, then greatest |
| 24 | i32 | The face, in a leaf; -1 in an inner box |
| 28 | u32 | 4, in all |
| 32 | u32 | Inner boxes: 1, 2, 4, 8, 16 or 32, the values the model's AABB tree uses; 0 in leaves |
| 36 | i32 | Index of the left child; -1 in a leaf |
| 40 | i32 | Index of the right child; -1 in a leaf |

- Box 0 is the root: no box names it as a child, and every box is
  reached from it, in all 980. Every child lies inside its parent's box.
  The boxes are stored parent first, then the left child's boxes, then
  the right's.
- The tree isn't the model's: it has the model's shape in only 100 of
  the 980.
- There are 2 x faces - 1 boxes and the leaves hold every face once, in
  all but `m02af_01a`, whose 110 leaves cover 110 of its 140 faces, as in
  its model.

### Adjacency

3 x i32 for each walkable face, in the faces' order: across each edge,
the neighbouring face's index x 3 + the neighbour's edge, or -1 for
none. The count is the walkable faces' in all 1,202 WOK files.

- It's symmetric, the neighbour pointing back the same way, in all but
  `m38aa_03`, which has two entries that don't.
- Two faces said to meet share the edge's two vertices, in all.

### Edges

The walkable faces' edges with no neighbour, 8 bytes each:

| Offset | Size | Field |
|---|---|---|
| 0 | i32 | Face x 3 + edge |
| 4 | i32 | -1 in 35,440; a number from 0 up in 3,926 |

- Every open edge is here once, and no other, in all.
- The number is the index, in the layout, of the room the edge leads to
  *(inferred)*. Read against each [layout](lyt.md) that holds the room,
  it's never the room's own index and only once past the layout's last
  room, and the room it names has an edge with this room's index in all
  but 32 of 3,996 cases. Those 32 name a `****` place in a `stunt_`
  layout, which has no walkmesh.

### Perimeters

u32 each: an index into the edges, one past the last edge of a closed
loop. They rise, and the last is the number of edges, in all. Each loop
is closed, its last edge ending where its first begins. 716 WOK files
have one loop, 122 two, 233 none.

### Surface materials

`surfacemat.2da` (the same in `2da.bif`, `global.rim` and
`miniglobal.rim`) has a row for each material, with its `label`,
`walk`, `walkcheck`, `lineofsight`, `grass`, `sound` and `name`. The
materials the walkmeshes use:

| Row | `label` | `walk` | `walkcheck` | `lineofsight` | `sound` | WOK faces | DWK | PWK |
|---|---|---|---|---|---|---|---|---|
| 1 | `Dirt` | 1 | 1 | 1 | `DT` | 57,142 | 56 | 3 |
| 2 | `Obscuring` | 0 | 0 | 1 | | 15,869 | 8 | |
| 3 | `Grass` | 1 | 1 | 1 | `GR` | 12,143 | | |
| 4 | `Stone` | 1 | 1 | 1 | `ST` | 6,501 | | |
| 5 | `Wood` | 1 | 1 | 1 | `WD` | 882 | | |
| 6 | `Water` | 1 | 1 | 1 | `WT` | 47 | | |
| 7 | `Nonwalk` | 0 | 1 | 1 | | 74,009 | 912 | 762 |
| 8 | `Transparent` | 0 | 1 | 0 | | 103 | | |
| 9 | `Carpet` | 1 | 1 | 1 | `CP` | 20 | | |
| 10 | `Metal` | 1 | 1 | 1 | `MT` | 18,534 | | |
| 11 | `Puddles` | 1 | 1 | 1 | `WT` | 16 | | |
| 13 | `Mud` | 1 | 1 | 1 | `WT` | 327 | | |
| 17 | `DeepWater` | 0 | 1 | 1 | | 29 | | |
| 19 | `NonWalkGrass` | 0 | 1 | 1 | | 3,966 | | |

The table's other rows are `NotDefined` (0), `Swamp` (12), `Leaves`
(14), `Lava` (15), `BottomlessPit` (16), `Door` (18), ten rows of `CRAP`
(20 to 29) and `Trigger` (30); no walkmesh uses them. `grass` is 1 for
`Grass` and `NonWalkGrass` only.

## In Reluva

- `Walkmesh` (`src/engines/odyssey/formats/bwm.h`) reads a WOK, PWK or
  DWK: its kind, the five points, the vertices, faces with their
  materials, normals and distances, the box tree, the walkable faces'
  adjacency, the open edges with their rooms, and the perimeters.
- It rejects, saying why: a file under 136 bytes or without `BWM V1.0`;
  a part running past the file's end; a face's vertex, a box's face or
  child, an edge's face or a perimeter's edge past the end of what it
  names.
- `reluva-tool odyssey formats <game folder>` reads every walkmesh of an
  install: 1,202 WOK, 196 PWK and 156 DWK, 191,329 faces, 39,366 open
  edges, as this page counts them.
- The data viewer's walkmesh page shows each, its faces coloured by
  material, the walkable ones bright by `surfacemat.2da`'s `walk`; the
  area page draws each room's over the rooms.
- `odyssey.unit.areas` (`tests/engines/odyssey/unit/areas.cpp`) builds a
  WOK and reads every part of it, and checks each reject.

## Sources and checks

- **Where the facts come from:** the files alone. The box tree's plane
  numbers are the model's, whose meanings are from Torlack's notes on
  Neverwinter Nights' models ([AABB meshes](mdl.md#aabb-meshes)); no
  published description of BWM was used.
- **How it was checked:** a throwaway reader over all 1,554 files: every
  header field, the parts' order and sizes to the end of each file, every
  face's vertices, normal and distance worked out again, the walkable
  faces' order, the adjacency both ways with each pair's shared vertices,
  the edges against every open edge, each perimeter's loop, the box tree
  from its root; then each WOK against its room model's AABB mesh, moved
  by the fifth point and by the room's position in its layout, the
  doors' and placeables' walkmeshes against their models, and the edges'
  numbers against the layouts.

## Open questions

- What the five points are for in doors' and placeables' walkmeshes, and
  why every PWK file leaves the third and fourth empty.
- Why the WOK has fewer vertices than its room's AABB mesh, why its faces
  and box tree come in another order, and why 27 of the 980 have points
  more than 0.01 from the model's, once placed.
- The box's field at 28 (always 4) and the header's at 108.
- What `walkcheck`, `lineofsight` and `grass` do, and what the 32 edges
  whose rooms don't point back, and the one past its layout, mean.
- Why the doors come in three walkmeshes, `0` to `2`: closed and open
  each way *(guessed)*.
