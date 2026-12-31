# Rogue Squadron 3D: models (`_HOB`)

> **Status:** decoded · **Code:** `src/engines/factor5/formats/model.cpp` · **Checked on:** English 1.3, all 186 files, 353 models · **Confidence:** confirmed unless marked

## Overview

The craft, walkers, buildings, weapons and scenery: one or more models to
a file, each a tree of nodes with meshes hung on them. Its
[materials](hmt.md) are in a file beside it.

Up is positive y, and the space is left-handed: drawn right-handed, the
writing on the models comes out mirrored.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | How many models |
| 4 | 4 | Where something after the models is, not worked out; 8 in files with none |
| 8 | 116 each | The models' headers |

Every place below is from the file's start.

### A model's header (116 bytes)

| Offset | Size | Field |
|---|---|---|
| 0 | 16 | Its name |
| 16 | 4 | Where the first node is |
| 20 | 4 | Where the list of nodes is: 2 bytes how many, 2 how many meshes, then for each node 4 bytes of flags and 4 its place. A node comes after its parent |
| 24 | 4 | Where the list of meshes is: 4 bytes, then for each node the places of its meshes, ended by a 0 |
| 40 | 4 | Where the nodes' names are, or 0: 10 bytes for each node but the first, a 9-letter name and the node's number |
| 44 | 4 | Where the meshes' names are, or 0: the mesh's place, a 7-letter name and its node's number, ended by a 0 |
| 48 | 4 | Where the points are, or 0 |
| 88 | 4 | Where a list of bounds is *(inferred)* |
| 92 | 12 | The lowest corner of the box it fills |
| 104 | 12 | The highest |

The rest isn't worked out.

### A node (132 bytes)

| Offset | Size | Field |
|---|---|---|
| 0 | 16 | The next, the one before, the parent and the first child: places, or 0 |
| 16 | 4 | Its first mesh |
| 28 | 52 | A 3 by 3 matrix that does nothing, then 0s, in all |
| 80 | 12 | Its pivot: the point it's scaled and turned about |
| 92 | 12 | Its scale: x, y, z |
| 104 | 16 | Its turn, a quaternion: w, x, y, z; all 0 for none |
| 120 | 12 | How far it's moved after that |

Its vertices are in its parent's space, so a node with nothing to do
leaves them where they are.

### A mesh (96 bytes)

| Offset | Size | Field |
|---|---|---|
| 20 | 4 | How many vertices |
| 24 | 4 | How many normals |
| 32 | 4 | Where its list of faces is, or 0; there, at 8 the first face's place and at 12 how many |
| 36 | 4 | Where the vertices are |
| 40 | 4 | Where the normals are |

A vertex or normal is three signed 16-bit numbers and 2 bytes of nothing;
256 is 1.

### A face

Faces follow one another, each as long as it says.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Flags, below |
| 5 | 1 | `0x20`: it has normals |
| 7 | 1 | Its size, in fours of bytes |
| 10 | 2 | Its material |
| 12 | 8 | Its corners' vertices, 2 bytes each |
| 20 | 4 or 8 | With normals: one for the face, or with flag `0x20` one for each corner; 2 bytes each |
| | 4 or 4 each | Its colour: red, green, blue, alpha; with flag `0x10`, one for each corner |
| | 4 each | With flag `0x04`, each corner's place on the texture, across and up from its bottom; 4096 is the whole of it |

| Flag | Meaning |
|---|---|
| `0x04` | Textured |
| `0x08` | Four corners, not three |
| `0x10` | A colour for each corner |
| `0x20` | A normal for each corner |

### Points

Where guns fire from, engines glow and the like, by their names
*(inferred)*. For each name: 7 letters, a byte of how many places it has,
and for each place 36 bytes: position, direction and up, three floats
each. A name of nothing ends them.

## In Reluva

`factor5::parseModels`; `placeInModel` takes a point of a node to the
model's space. The data viewer's *Models* page turns them about.

## Sources and checks

- **Where the facts come from:** the files' bytes, each list's end meeting
  the start of the next.
- **How it was checked:** every face's size comes to what its flags say.
  The box worked out from the vertices is the header's in 344 of the 353
  models. The other nine are a logo, `koelsch` and seven craft. The
  models were looked at, their textures and lettering the right way round.
  `factor5.unit.formats` reads a model built in the test.

## Open questions

- Why the nine boxes differ. In the craft it may be parts shown only at
  times: the engines' glows, or wings in another place *(guessed)*.
- What turns the walkers the right way up: they're stored upside down,
  their feet at 0 and their heads below.
- The rest of the header, the nodes' flags and the list of bounds.
