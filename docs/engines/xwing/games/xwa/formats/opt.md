# X-Wing Alliance: 3D models (`.OPT`)

> **Status:** decoded · **Code:** `src/engines/xwing/formats/model.cpp` · **Checked on:** English 1.0, all 329 files · **Confidence:** confirmed unless marked

## Overview

`FLIGHTMODELS/`: ships, stations, cockpits, weapons, asteroids, and the
rooms and hangars of the front end. A model is a tree of nodes, saved as
it was in memory: its pointers are the addresses it was built at. It has
meshes (2,277 in all the files), each with its shape at one or more
levels of detail (62,965 faces), and textures (5,385).

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | -5 |
| 4 | 4 | The file's size less 8 |
| 8 | 4 | The address the byte at 8 was at. A pointer less this, plus 8, is an offset in the file |
| 12 | 2 | Not known |
| 14 | 4 | How many root nodes |
| 18 | 4 | Pointer to their pointers |

### Nodes

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Pointer to its name, or 0 |
| 4 | 4 | What it is |
| 8 | 4 | How many children |
| 12 | 4 | Pointer to their pointers; one can be 0, for no child |
| 16 | 4 | How many of what its data holds |
| 20 | 4 | Pointer to its data; in a group, meaningless |

| Kind | Data | What it is |
|---|---|---|
| 0 | | A group |
| 1 | Below | Faces |
| 3 | 3 floats each | A mesh's vertices |
| 7 | A name of 8 characters and a zero | A texture elsewhere in the file, by name |
| 11 | 3 floats each | A mesh's normals |
| 13 | 2 floats each | A mesh's texture vertices |
| 20 | Below | A texture |
| 21 | A float for each child | Levels of detail |
| 22 | 4 bytes and 3 floats | A point on the mesh, of a kind: guns, docking *(inferred)* |
| 23 | 12 floats | What the mesh turns about, and three axes 32767 long |
| 24 | | A choice of textures, its children: a squadron's markings |
| 25 | 72 bytes | The mesh's part in the ship, by number at 0; its size, centre and box; its number as a target |
| 26 | A byte a pixel | A texture's opacity; a child of the texture |
| 28 | 72 bytes | An engine's glow |

Every root is a mesh's group, but for five that are textures. A mesh's
group has nodes 3, 13, 11, 25, any 22 and 28, and 23; then the levels of
detail, mostly in a group after two or three empty children. Three
meshes have all their nodes in the inner group.

### Levels of detail

A child for each level, the most detailed first, and a float for each:
the smaller, the further away it's still used; the last is 0 *(inferred)*.
A level is a group of textures (20, 7 or 24) and faces (1) in turn. Faces
use the texture before them; two runs of faces can share one.

### Faces

The number of edges (4 bytes), then 64 bytes a face: four vertices, four
edges, four texture vertices and four normals, each a number (4 bytes)
into the mesh's own; the fourth is -1 in a triangle. After them all come
each face's normal (3 floats), then two vectors a face (6 floats) for how
its texture lies *(inferred)*.

Five faces of all the files name a vertex their mesh hasn't.

### Textures

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Pointer to its palette; textures share them |
| 4 | 4 | 0 |
| 8 | 4 | Width times height |
| 12 | 4 | The same with the smaller sizes that follow |
| 16 | 4 | Width |
| 20 | 4 | Height |
| 24 | | An index a pixel, then the picture at half the size, and so on |

The first row is at texture coordinate 0. A palette is 16 shades of 256
colours, darkest first, each 2 bytes, 5, 6 and 5 bits. Shade 8 is the
colours as they were painted *(inferred)*: the darkest are about 0.4
times as bright, the brightest over 2.5 times.

One texture, in `ASTEROID03.OPT`, has no pixels. Six names, all in
`LIGHTCALAMARICRUISER.OPT`, are of textures that aren't there; the other
4,871 are in the same file.

## In Reluva

`parseModel` (`src/engines/xwing/formats/model.h`) reads a `Model`:
meshes, textures, opacity, points; it counts the engines' glows, and
leaves out the faces and names above, counting them (`badFaces`,
`missingTextures`). The data viewer's Models page draws a model lit from
beside the camera, through the palettes' shades, with its markings (`M`)
and levels of detail (`L`). `reluva-tool xwing formats <install> -only
.opt` reads them all.

## Sources and checks

- **Where the facts come from:** the files compared.
- **How it was checked:** every node of all 329 followed, and every
  mesh, face and texture counted twice, by the reader and by a separate
  script: the same. Which way up textures are was settled by drawing the
  X-wing and the B-wing both ways: the other way puts blank parts of the
  textures on the ships. `xwing.unit.models` reads one made in the test.

## Open questions

- The 2 bytes at 12, the kinds of node 22's points and node 25's
  parts, and the fields of the engine's glow.
- How far off each level of detail is used.
