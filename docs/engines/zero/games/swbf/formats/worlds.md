# Star Wars Battlefront: worlds and settings (`wrld`, `sky_`)

> **Status:** partial · **Code:** `src/engines/zero/formats/worlds.cpp`, `src/engines/zero/formats/config.cpp`, `src/engines/zero/render/map_scene.cpp` · **Checked on:** English 1.0, all 21 maps · **Confidence:** confirmed unless marked

## Overview

What a map has besides its [ground](terrain.md): the things placed in it,
its sky and its light. Each map's file has one world, one terrain and one
sky.

## Layout

### A world (`wrld`)

| Chunk | Holds |
|---|---|
| `NAME`, `TNAM`, `SNAM` | Its name, its terrain's and its sky's. `yav1`'s sky has another name |
| `INFO` | Not worked out |
| `inst` | Something placed: an `INFO` and its own properties, a `PROP` each |
| `regn`, `BARR`, `Hint` | Regions, barriers, and hints for the computer's soldiers *(inferred)*; only counted |

An `inst`'s `INFO` holds its [class](classes.md) (`TYPE`), its name
(`NAME`) and its place (`XFRM`, as
[a bone's](models.md#a-skeleton-skel), in the world).

Its model is the last `GeometryName` of its own properties, or its
class's, less `.msh`. Of 8,040 things placed, 1,176 have none: sounds,
places where vehicles come, dust, grass.

### Settings (`sky_`, `prp_`, `bnd_`)

The same layout serves a map's sky, its foliage (`prp_`), its bounds
(`bnd_`) and other kinds. `NAME` is a hash. Then each setting is a `DATA`
chunk:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Its name, [hashed](ucfb.md#hashed-names) |
| 4 | 1 | How many values |
| 5 | 4 each | The values: floats, or where a text is |
| after | 4 | The size of its texts |
| after | that | Its texts, each ending in 0 |

A text's place counts from the texts' size, so the first is at 4. A
`SCOP` chunk holds the settings within the one before it.

### A sky

| Setting | Within it, as used here |
|---|---|
| `SkyInfo` | `FogColor`, `FogRange` (from, to), `AmbientColor` |
| `SunInfo` | `Angle` (round, up; in degrees), `Color` |
| `DomeInfo` | `DomeModel`, for each its `Geometry`: a model about 7 metres round, drawn behind everything *(inferred)* |

Colours are 0 to 255. Others named and not used yet are `NearSceneRange`
and `FarSceneRange`, `TopDirectionalAmbientColor` and
`BottomDirectionalAmbientColor`, a dome's `Offset`, and `LowResTerrain`.

## In Reluva

`readWorld`, `readClass` and `readConfig` read them; `Catalog` finds what
they name, in the map's file first; `MapScene` draws the whole. What's
used of the sky is drawn as its names suggest *(inferred)*.

## Sources and checks

- **Where the facts come from:** the files. The settings' names were found
  by hashing likely words.
- **How it was checked:** `reluva-tool zero open` reads all of them. Every
  class named is there, and every model. The maps were looked at in the
  data viewer: buildings stand on their ground, bridges meet. The unit
  tests are in `zero.unit.maps`.

## Open questions

- What the unused settings do, and the names of several.
- Regions, barriers, hints, `PATH` and `plan`.
- Bespin's ground (`bes1`) is a flat sea with Kamino's water on it, and its
  fog is pure red. The game may well show neither.
