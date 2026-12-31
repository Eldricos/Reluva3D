# LEGO Chess: the models (`.msh`)

> **Status:** decoded · **Code:** `src/engines/legochess/formats/model.cpp` · **Checked on:** the English release, 1,783 of 1,785 files (December 2026) · **Confidence:** from the code

## Overview

A model's shape: its vertices and faces, in parts that each move on their
own. The chess pieces, the boards, the rooms and everything in the
captures are models. Beside each `.msh` is an `.fmp` of the same name,
with its faces' textures ([fmp.md](fmp.md)); one that moves has an `.ani`
([ani.md](ani.md)), and one whose faces change a `.mod`
([mod.md](mod.md)). The program loads them at 0x44c430.

## Layout

The header, 72 bytes. Offsets are from the file's start.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | kind: 1, a tree of parts (1,741 files), or 0, one body (44); the code has a kind 2 (0x44f040), which no file is |
| 4 | 16 | one body: the centre and radius of the sphere round it |
| 20 | 4 | how many vertices |
| 24 | 4 | how many faces |
| 32 | 4 | where the vertices are |
| 36 | 4 | where the faces are, always 72 |
| 48 | 4 | where the smoothing masks are |
| 60 | 4 | a tree: where the parts are |
| 64 | 4 | a tree: where the frame is |

The parts of the file follow each other in the order faces, vertices,
masks, parts, frame, nodes; the parts end where the frame starts, which is
how many there are.

- **A vertex** is three floats. Y points down.
- **A face** is four numbers: three vertices, counted from its part's
  first, and the number of its normal.
- **A mask** is one number for each face. Two faces of a part that meet at
  a vertex and have a bit in common are lit there as one round surface
  *(inferred)*.
- **A part** is nine numbers: its first vertex, how many, its first face,
  how many, and five that are 0.
- **The frame** is where the nodes are, and the centre and radius of the
  sphere round the model: 20 bytes, as a frame of an `.ani`.

### A node

One for each part, 60 bytes; the first is the tree's root.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | its part |
| 4 | 4 | the first node placed after it, `0xffffffff` for none |
| 8 | 4 | the next node placed after the same one |
| 12 | 36 | its turn: a matrix of 3 by 3 floats |
| 48 | 12 | its position |

A point is a row, multiplied by the matrix from the left, the position then
added; and the result again by the node above (0x44c910, 0x456e90,
0x4571f0).

## Behaviour

A face is drawn when its corners run clockwise on the screen (0x44cb47),
so its back isn't seen. Far away, the program takes a simpler model in
place of a piece's own, if it has one (0x44c650).

## In Reluva

`Mesh` reads a file and checks it; `placeParts()` works out where its
parts are. The viewer's second page shows each model in 3D, with its
animations. The viewer lights it in its own way, from one side, not with
the program's lights.

- `reluva-tool legochess model <game folder> <model>` says what a model
  has: its parts, and its faces by their textures.

## Sources and checks

- **Where the facts come from:** the program's loader and drawing, at the
  addresses above, and the files compared.
- **How it was checked:** every file read, with each offset, count and
  index in it inside the file; figures, boats and landscapes looked at in
  the viewer; `legochess.unit.models`, on models built in the test, damaged
  ones too.
- **Two files aren't read:** `western/scene1/BGModels/obj0/obj.msh` and
  `obj1/obj.msh` are of another layout, as are the files beside them. The
  program doesn't name their folder.

## Open questions

- The header's other numbers, and the five of a part that are always 0.
