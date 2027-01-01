# Game++: models (`.rto`, `.3dm`)

> **Status:** partial · **Code:** `src/engines/gamepp/formats/model.cpp` · **Checked on:** US retail 1.0, all 725 models · **Confidence:** confirmed unless marked

## Overview

A model is a set of parts, each some triangles with a material, hanging
on joints. Units, buildings, plants and the ground itself are models, in
`Subsystems/RE3D/Models/`. Each file is named by its id, as a signed
number, then a name: `-357922164_VADER_BONES01.rto`. A script's folder
has a `.3dm`, whose 4 bytes are the id of the model it means. The
animations are in [rta.md](rta.md).

## Layout

All numbers are little-endian, 4 bytes unless said. A string is its
length, then its characters. A flag is a byte, 0 or 1. Files are of
versions 1 to 7.

| Size | Field |
|---|---|
| 4 | Id |
| 4 | Version |
| 7 × 4 | How many parts, nodes, vertex lists, primitive lists, materials, joints and mounts |
| 16 | A sphere round it: centre, radius |
| 4 | 4 flags; the third is set in the 7 models with weights, the others alike in all |
| | The parts, mounts, nodes, vertex lists, primitive lists, materials and joints, in that order |
| | From version 3: the ground's pieces, then the parts of each |

| Record | Fields |
|---|---|
| Part | Visible (flag); its node, vertex list, primitive list, material and joint, each by number |
| Mount | Name (string); joint; a number; 3 × 3 axes; place. Where something is fixed on *(inferred)* |
| Node | Parent; joint; sphere; from version 5 how many nodes are beneath it; from version 6 a number not worked out |
| Joint | Name (string); parent; place, in the model at rest |
| Ground's piece | Joint; centre; a count and as many distances, squared |
| A piece's parts | First part; the one after the last; piece; level; the piece beside it; that one's level |

A joint's parent comes before it, or is itself: such a joint is a root.

### A vertex list

| Size | Field |
|---|---|
| 4 | Count |
| 4 | Flags: whether each has a place, a normal, a colour, a second colour |
| 4 | How many sets of texture coordinates |
| 1 | Flag: weights |
| | Each vertex: place (12), normal (12), colours (4 each), texture coordinates (8 a set), weights |

A vertex's weights are a count and as many pairs of joint and weight;
before version 4, one joint. Joints are numbered from 0.

### A primitive list

How many points, lines, triangles and quads (4 × 4), then their vertices'
numbers, 2 bytes each, in that order. The game's have only triangles.

### A material

| Size | Field |
|---|---|
| | Name (string) |
| 1 | Flag: whether anything follows |
| | From version 2: its name again (string) |
| 12 | 3 numbers: the second says what of the texture is seen through; the others are 0 in all |
| 4 | 4 flags: the fourth is whether it's seen from both sides; the others not worked out |
| 16 | 4 colours, red, green, blue, to 127, and alpha, to 255: its own, what an ambient light is by, its shine *(inferred)*, and its glow, whatever the light |
| 24 | 6 numbers; not worked out |
| | 2 textures: file name (string), 2 numbers, 2 flags, a number. The second's name is empty in all |

| Seen through | |
|---|---|
| 0 | Nothing |
| 1 | Where the picture is magenta (255, 0, 255) *(inferred)* |
| 2 | By the picture's alpha *(inferred)* |
| 4 | Not worked out: one material |

## Behaviour

- **Axes.** x is right, y up and z ahead. The Millennium Falcon's cockpit
  comes out on its right side so *(inferred)*.
- **A part's vertices** are placed from where its joint is.
- **Weights.** A vertex with weights follows those joints instead, each
  from where it is at rest (0x71f920).
- **The ground's levels.** A piece is at the last level whose distance,
  from the camera to its centre, has been passed. Parts are drawn when
  their piece is at their level and the one beside it is at the other
  one; or, if the two levels are the same, when the one beside is at that
  or a finer one (0x71f420). So each join between levels has its own
  triangles.

## In Reluva

- `readModel` reads one and checks that all its numbers lead to something;
  `poseOf` places its joints and `placeVertices` a part's vertices.
- The data viewer draws them ([data-viewer.md](../systems/data-viewer.md)),
  and so does `reluva-tool gamepp picture`.

## Sources and checks

- **Where the facts come from:** the files, and `focom.exe`: its reader
  (0x712f80), posing (0x71e880), weights (0x71f920) and levels (0x71f420).
- **How it was checked:** all 725 are read to their last byte with every
  number in range, 1,315,404 triangles, and a separate reader agrees. A
  sample was drawn and looked at: units, characters, buildings, grounds.
  Of the materials, 77 have a texture with magenta in it: 74 are of kind
  1 and 3 of kind 2. `gamepp.gamedata.contents` keeps the counts, and
  `gamepp.unit.model` tries made-up models, whole and damaged.
- **Confidence:** confirmed for the layout; the rest from the code, or
  marked.

## Open questions

- Twenty models name 29 textures the archive doesn't have, and are drawn
  plain. What the game does then hasn't been seen.
- What a node's last number, a material's other flags and numbers, and a
  texture's are.
