# Mini Golf Master 2: models (`.ABC`)

> **Status:** partial · **Code:** `src/engines/lithtech/formats/model.cpp` · **Checked on:** the English release, all 59 · **Confidence:** confirmed unless marked

## Overview

A shape of triangles, a tree of nodes that carry its vertices, and
animations that move the nodes. The flag, the trees, the castles and the
other decorations are models. The skin isn't named in the file: the
object that stands the model in a world names it.

## Layout

Little-endian. A text is a 16-bit length, then its letters.

### Sections

Each section starts with its name, a text, and the position of the next
one, or -1 in the last. All 59 have the same six, in this order.

### Header

Two texts: `MonolithExport Model File v6`, and a command for the engine,
`DrawIndexedDist 5000` or nothing.

### Geometry

| Size | Field |
|---|---|
| 24 | 6 floats: a box *(inferred)* |
| 4 | How many simpler shapes there are for drawing it far off *(inferred)*; 5 models have some |
| 2 each | One more number than that: 0, then how many extra vertices each has |
| 4 | How many triangles |
| 33 each | The triangles: 6 floats, the texture's place at each corner (0 to 1); three 16-bit vertices; a normal of 3 signed bytes |
| 4 | How many vertices, the extra ones too |
| 4 | How many of them the whole shape has |
| 20 each | The vertices: 3 floats, the place from its node; a normal of 3 signed bytes; its node, a byte; two 16-bit numbers |

An extra vertex's last two numbers are the vertices it stands in for
*(inferred)*. In the others they mean nothing.

The game holds the texture's places between 0.0001 and 0.9999.

### Nodes

The first node, then each node's children after it, all in the same form:

| Size | Field |
|---|---|
| 24 | 6 floats: a box *(inferred)* |
| text | Name |
| 2 | Its number, in the order they come |
| 1 | Flags: 1 for the first. 4 is set in those with moved vertices |
| 4 | How many vertices the animations move one by one |
| 2 each | Those vertices |
| 4 | How many children |

Only `FLAG.ABC` and `ARTERY.ABC` have moved vertices.

### Animation

A 32-bit count, then each animation:

| Size | Field |
|---|---|
| text | Name |
| 4 | Length in milliseconds, the time of its last key |
| 24 | 6 floats: a box *(inferred)* |
| 4 | How many keys |
| per key | Its time in milliseconds, 6 floats of 0, and an empty text |
| per node | What follows |

For each node, in the order of their numbers:

| Size | Field |
|---|---|
| 28 per key | Its place from its parent, 3 floats, and its turn, a quaternion x, y, z, w |
| 3 per key and moved vertex | The moved vertices' places, 3 unsigned bytes each, a key at a time |
| 24 | What those bytes are multiplied by, and then what's added, 3 floats each |

### AnimDims

3 floats for each animation: half its size along each axis *(inferred)*.

### TransformInfo

Two 32-bit numbers, both 0; not known.

## Behaviour

- **Between two keys,** a node's place and turn, and a moved vertex's
  place, are part of the way from one to the next *(inferred)*.
- **The turn** is from the node's own axes to its parent's.

## In Reluva

- `readModel` and `poseModel` (`formats/model.cpp`): the second gives the
  vertices as they stand at a time in an animation.
- **Data viewer:** the Models page draws each in the skin of its own name,
  if there is one, and plays its animations. Holes stands them where their
  worlds do.
- `reluva-tool lithtech models <archive>` reads every one.

## Sources and checks

- **Where the facts come from:** the files, and the loader in `client.exe`:
  the sections (0x1ce0fb5), the geometry (0x1ce1740), the nodes (0x1ce1a30)
  and the animations (0x1ce1b60).
- **How it was checked:** all 59 read to the last byte, with each section
  ending where the one before said. Drawn in their holes, the letters,
  castles, trees and animals stand whole. The flag on Wood Ridge A's first
  hole is where the game draws it.

`DECOS/JTREE.ABC` is dark all over: every corner of it has the same place
in its texture. No world uses it.

## Open questions

- The nodes' flag 2 and flag 32, and `TransformInfo`.
- How far off the simpler shapes are used.
