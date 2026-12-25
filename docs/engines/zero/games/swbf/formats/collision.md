# Star Wars Battlefront: collision (`coll`, `prim`)

> **Status:** decoded · **Code:** `src/engines/zero/formats/collision.cpp` · **Checked on:** English 1.0, all 724 `coll` and 434 `prim` chunks · **Confidence:** confirmed unless marked

## Overview

What a model is bumped into as: a mesh of flat faces, a list of simple
shapes, or both. Which of them stop what is up to the
[class](classes.md), as [collision.md](../systems/collision.md) tells.

## Layout

### A mesh (`coll`)

| Chunk | Holds |
|---|---|
| `NAME` | Its name, the model's |
| `NODE` | A bone. The points are in the model's own space all the same |
| `POSI` | The points, three floats each |
| `TREE` | The faces, in a tree of boxes. Only its `LEAF` chunks are read |

A `LEAF` is one face:

| Offset | Type | What |
|---|---|---|
| 0 | `uint8` | How many corners, 30 at most in the files |
| 1 | 6 × `uint8` | Its box, a byte a side *(inferred)*; not used |
| 7 | `uint16` each | Its corners' numbers in `POSI`, in order round it |

### Shapes (`prim`)

`INFO` has the model's name first. Then, for each shape:

| Chunk | Holds |
|---|---|
| `NAME` | Its name, by which classes choose it |
| `PRNT` | The bone it's fixed to |
| `XFRM` | Where it is in the bone's space, as a skeleton's |
| `DATA` | A `uint32` kind and three floats of size |

| Kind | Shape | Size |
|---|---|---|
| 0, 1, 3 | Ball | Its radius |
| 2 | Cylinder along its y axis | Its radius, then its whole height |
| 4 | Box | Half its size along each axis |

The kinds are by the program's jump table (0x401cb8). That a cylinder's
height is whole and a box's sizes are halves is from comparing them with
the models they're for.

## In Reluva

`readCollisionMesh` and `readCollisionShapes` read them. The reader halves
a cylinder's height, so that all sizes are from the middle.

## Sources and checks

- **Where the facts come from:** the files, and the program at the address
  given.
- **How it was checked:** the unit test `zero.unit.collision`; every chunk
  of the game read, 85,815 faces, with none left over.

## Open questions

- How the tree's boxes are scaled. Reluva finds faces by squares of the
  map instead.
