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
| 22 | 4 bytes and 3 floats | A [point on the mesh](#points), of a kind |
| 23 | 12 floats | What the mesh turns about, and three axes 32767 long |
| 24 | | A choice of textures, its children: a squadron's markings |
| 25 | 72 bytes | The mesh's [part in the ship](#parts); its size, centre and box; its number as a target |
| 26 | A byte a pixel | A texture's opacity; a child of the texture |
| 28 | 72 bytes | An engine's [glow](#glows) |

Every root is a mesh's group, but for five that are textures. A mesh's
group has nodes 3, 13, 11, 25, any 22 and 28, and 23; then the levels of
detail, mostly in a group after two or three empty children. Three
meshes have all their nodes in the inner group.

### Levels of detail

A child for each level, the most detailed first, and a float for each. A
level is used up to 1 over it away, in the model's units, so the last, 0,
however far; the settings' detail divides it (`0x480ddf`)
*(from the code)*.
A level is a group of textures (20, 7 or 24) and faces (1) in turn. Faces
use the texture before them; two runs of faces can share one.

### Points

By the function that takes them from a model, `0x4305e0`, and what it
does with each *(from the code)*:

| Kind | What it is |
|---|---|
| 1 to 6, 9 to 11, 18 | Guns: weapon number `0x117` and the kind, an ion cannon for 5. A craft has up to three such, and up to 16 guns |
| 7, 8, 12 to 17 | Warhead launchers, up to two such |
| 19 | One of a list that isn't used |
| 20 | In cockpits: read apart |
| 21 | Up to 9 places to dock at or park (`0x4b0aa1`) |
| 22, 23 | Inside a hangar, where its craft start (`0x41800f`) |
| 24 | Outside it, where they head |
| 25, 26 | A smaller craft's way out of a ship and back in *(inferred)* |
| 27, 28 | Where another docks with it, above or below |
| 29, 30 | Where it docks with one of those: 29 with 27, 30 or 29 with 28 (`0x492ea1`) |
| 31 | The pilot's eye (`0x493fde`) |
| 39 | Up to 8 places in a big station or ship, near which a hit counts otherwise (`0x4ded8b`) *(inferred)* |

### Parts

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Which part, by the table below |
| 4 | 4 | 1: it takes damage of its own (`0x40fd9c`); 2: it can be shot off *(inferred)* (`0x41d9fd`) |
| 8 | 3 × 4 | Its size |
| 20 | 3 × 4 | Its centre |
| 32 | 6 × 4 | Its box |
| 56 | 4 | Its number as a target |
| 60 | 3 × 4 | That target's place |

The parts' names are `STRINGS.TXT`'s from `KCOMPHULL` on, in their order
*(inferred)*. How much each
can take, out of 255, is at `0x59e2d8` *(from the code)*:

| Part | Name | Takes |
|---|---|---|
| 0, 1, 18, 27 | Hull | 255 |
| 2, 20 | Wing | 255 |
| 3 | Fuselage | 255 |
| 4, 21 | Laser turret | 24 |
| 5 | Laser gun | 4 |
| 6 | Engine | 255 |
| 7 | Bridge | 255 |
| 8 | Shield generator | 96 |
| 9 | Energy generator | 16 |
| 10, 22 | Warhead launcher | 32 |
| 11, 13, 23, 25 | Communications | 48 |
| 12, 24 | Beam | 48 |
| 14 | Docking platform | 112 |
| 15 | Landing platform | 255 |
| 16 | Hangar | 255 |
| 17 | Cargo | 255 |
| 19 | Antenna | 255 |
| 26 | Hatch | 16 |
| 28, 29 | Weapons | 7, 14 |
| 30 | Power regulator | 32 |
| 31 | Reactor | 32 |

### Glows

By the code that draws them, `0x42b700` *(from the code)*:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | 0; another isn't drawn |
| 4, 8 | 4 each | Its colours inside and at the edge: alpha, red, green, blue |
| 12 | 3 × 4 | How wide, high and long it is |
| 24 | 3 × 4 | Where it is |
| 36 | 3 × 12 | Its three axes |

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

- The 2 bytes at 12.
- What the points of kinds 19 and 39 are for.
