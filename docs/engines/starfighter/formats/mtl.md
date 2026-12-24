# Star Wars: Starfighter: materials (`.mtl`)

> **Status:** partial · **Code:** `src/engines/starfighter/formats/model.cpp` · **Checked on:** English (US) 1.0, 9,419 files · **Confidence:** confirmed on the files unless marked

## Overview

How a part of a mesh looks, in text: its colour, its pictures and how
they're put on. 9,418 are in the models' packfiles, and `default.mtl` beside
them.

## Layout

`MATERIAL`, the version (1.3, or 1.2 in two), then a line for each:

| Line | What it says |
|---|---|
| `map` name file set clampU clampV | A picture: the `.tga`, or nothing for none; which of the mesh's sets of texture coordinates; whether each edge is held (1), or the picture repeats (0) *(inferred)* |
| `diffuse` red green blue n, then n × (blend, map, strength) | The colour, and the pictures over it. In 1.2 there's no strength |
| `specular` n, then as for `diffuse`, after a number | A picture for shine |
| `reflection` | The same for reflections; also `add` or `multiply` |
| `material` five of `true` and `false` | The first isn't read; then lit by itself, added to what's behind, flat shaded, wire frame (0x10016ee8 in `LEC3DEngine.dll`) *(from the code)* |
| `USERDATA` n, and n lines | The artist's notes |

Where there are two pictures over the colour, 1,608 materials, the second is
a fine pattern seen from near, on the mesh's second set of coordinates, and
is mixed in by its strength, 0.02 to 0.5 *(inferred)*.

### Notes

| Note | What it does *(inferred)* |
|---|---|
| `twosided`, `doublesided=true` | Seen from behind too |
| `scroll=`u`,`v | The picture moves, in pictures a second |
| `animatetexture=`columns`,`rows`,`rate | The picture is cut into frames, shown one after another |
| `nofog`, `no fog` | Fog leaves it alone |
| `alpha=false`, `noalpha` | The picture's alpha isn't used |

## In Reluva

`readMaterial()`. The viewer draws the first picture, the second mixed into
it, what's added to what's behind, movement and frames. It doesn't draw
`specular` and `reflection`, or use `alpha=false`.

## Sources and checks

- **Where the facts come from:** the files' text, and `LEC3DEngine.dll`'s
  code for the `material` line.
- **How it was checked:** `reluva-tool starfighter read` reads all of them.
  The set of coordinates is 1 only in materials of meshes with two sets.

## Open questions

- The number after `specular`, and the other notes.
- The pictures some name that aren't among the game's (`r_2ndweapon.tga`).
