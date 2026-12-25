# Star Wars Battlefront: worlds and settings (`wrld`)

> **Status:** partial · **Code:** `src/engines/zero/formats/worlds.cpp`, `src/engines/zero/formats/config.cpp` · **Checked on:** English 1.0, all 21 maps · **Confidence:** confirmed unless marked

## Overview

What a map has besides its [ground](terrain.md) and [sky](sky.md): the
things placed in it; and the settings its sky and more are kept as. Each map's file has one world, one terrain and one
sky.

## Layout

### A world (`wrld`)

| Chunk | Holds |
|---|---|
| `NAME`, `TNAM`, `SNAM` | Its name, its terrain's and its sky's. `yav1`'s sky has another name |
| `INFO` | Not worked out |
| `inst` | Something placed: an `INFO` and its own properties, a `PROP` each |
| `regn` | A region, below |
| `BARR`, `Hint` | Barriers, and hints for the computer's soldiers *(inferred)*; only counted |

An `inst`'s `INFO` holds its [class](classes.md) (`TYPE`), its name
(`NAME`) and its place (`XFRM`, as
[a bone's](models.md#a-skeleton-skel), in the world).

Its model is the last `GeometryName` of its own properties, or its
class's, less `.msh`. Of 8,040 things placed, 1,176 have none: sounds,
places where vehicles come, dust, grass.

### A region (`regn`)

A part of the map, whose name says what it's for: `soundspace cave`,
`soundstream bes_amb_wind 1.0` ([sound.md](../systems/sound.md)). Its
`INFO` holds:

| Chunk | Holds |
|---|---|
| `TYPE` | `box`, `sphere` or `cylinder` |
| `NAME` | Its name |
| `XFRM` | Its place, as an `inst`'s |
| `SIZE` | Half its size along its own three axes. A sphere's radius is the length of the three together (0x416442) |

A cylinder stands along its second axis, and is as wide as the other two
sizes' corner (0x606539).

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

A text's place counts from the end of the first value, so with one value
the first text is at 4, and with three at 12. A
`SCOP` chunk holds the settings within the one before it.

## In Reluva

`readWorld`, `readClass` and `readConfig` read them; `Catalog` finds what
they name, in the map's file first; `MapScene` draws the whole, as
[drawing.md](../systems/drawing.md) says.

## Sources and checks

- **Where the facts come from:** the files. The settings' names were found
  by hashing likely words.
- **How it was checked:** `reluva-tool zero open` reads all of them. Every
  class named is there, and every model. The maps were looked at in the
  data viewer: buildings stand on their ground, bridges meet. The unit
  tests are in `zero.unit.maps`.

## Open questions

- Barriers, hints, `PATH` and `plan`, and a region's own properties (`PROP`).
