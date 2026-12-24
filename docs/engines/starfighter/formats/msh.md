# Star Wars: Starfighter: meshes (`.msh`)

> **Status:** decoded · **Code:** `src/engines/starfighter/formats/mesh.cpp` · **Checked on:** English (US) 1.0, 12,298 files · **Confidence:** confirmed on the files unless marked

## Overview

The surfaces of a model's parts: points, colours, normals, texture
coordinates and triangles. 12,297 are in the models' packfiles
([pak.md](pak.md)), named by the model's tree ([mdl.md](mdl.md)); one,
`default.msh`, is beside them.

## Layout

All numbers little-endian.

| Size | Field |
|---|---|
| 11 | `MESH`, `2.0`, each with a line's end (CR LF) |
| 2 | How many parts, 1 to 11 |

### Part

| Size | Field |
|---|---|
| ... | The material's file name ([mtl.md](mtl.md)), with a line's end |
| 2 | *n*, how many points |
| 12 × *n* | Each point: x, y, z, 32-bit floats |
| 2 | How many colours: 0 or *n* |
| 4 × that | Each point's red, green, blue, alpha |
| 2 | How many normals: 0 or *n* |
| 12 × that | Each point's normal |
| 2 | How many sets of texture coordinates, 0 to 2 |
| 8 × *n* × that | Set by set, each point's u, v |
| 2 | How many triangles |
| 6 × that | Each triangle's three points, by number from 0 |

z is up. A picture repeats past 0 to 1; v grows downwards from the
picture's top row, once the picture is the right way up.

### Version 1.2

`default.msh` is the same in text: the parts' count, then the same fields in
the same order, a point, colour, normal, coordinate or triangle to a line,
its numbers parted by commas.

## In Reluva

`readMesh()`. The viewer's Models page draws them: lit by the normals where
there are no colours, and tinted by the colours where there are. Whether the
game does both together isn't known.

## Sources and checks

- **Where the facts come from:** the files' bytes.
- **How it was checked:** `reluva-tool starfighter read` reads every one to
  its end with nothing left over, and every triangle's points are there.
  Ships, droids, buildings and a canyon drawn on the Models page are whole,
  with their pictures the right way round.
