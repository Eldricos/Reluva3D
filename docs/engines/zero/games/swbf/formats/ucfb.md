# Star Wars Battlefront: the container (`.lvl`, `.bnk`, `.mvs`)

> **Status:** partial · **Code:** none yet · **Checked on:** English 1.0, all 141 files · **Confidence:** confirmed unless marked

## Overview

Every data file but `device.def` is a tree of chunks, starting with the
tag `ucfb`: maps, sides, menus, sounds and films alike.

## Layout

### A chunk

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Tag: four letters, digits or `_`, or a [hashed name](#hashed-names) |
| 4 | 4 | The data's size |
| 8 | size | Its data, or more chunks |

The next chunk starts at the next multiple of 4 bytes; the padding isn't
in the size. A file is one `ucfb` chunk, which ends with the file. A
chunk doesn't say whether it holds data or chunks: that goes by its tag.

### Nested levels

A `lvl_` chunk (149 of them, in `mission.lvl`, `SIDE/` and `Sound/`)
starts with 8 bytes before its chunks:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | The level's name, hashed: in `mission.lvl`, its script's |
| 4 | 4 | The size of what follows: the chunk's, less 8 |

### Hashed names

Many names are kept as 32-bit hashes: FNV-1a (start 0x811c9dc5, multiplier
0x01000193) of the name in lower case. The sound and film files use them
as tags, and the classes for their properties' names. A name can be
checked against its hash but not had back from it.

### What the chunks hold

At the top level of all the files but the sounds and films; the nested
levels hold more of the same:

| Tag | Count | Holds |
|---|---|---|
| `tex_` | 2,255 | A [picture](textures.md) |
| `modl`, `skel`, `gmod` | 1,213, 899, 831 | A model, its skeleton, and which of its models is drawn at which distance *(inferred)* |
| `coll`, `prim` | 653, 279 | Collision: a mesh in a tree, and simple shapes *(inferred)* |
| `entc`, `expc`, `wpnc`, `ordc` | 750, 25, 12, 10 | [Classes](classes.md) |
| `fx__` | 205 | An effect |
| `scr_` | 107 | A [script](scripts.md) |
| `zaa_`, `zaf_` | 17, 20 | Animations *(inferred)* |
| `SHDR` | 26 | A kind of material's shaders, in Direct3D 9 bytecode |
| `wrld`, `tern`, `sky_`, `bnd_`, `prp_` | 21, 21, 21, 18, 16 | A map's objects, terrain, sky, bounds and foliage *(inferred)* |
| `PATH`, `plan` | 21, 21 | A map's paths, and the hubs and connections the computer's soldiers go by *(inferred)* |
| `Locl`, `font` | 6, 5 | Text by language, and fonts |
| `load`, `mcfg` | 1, 1 | The loading screen's settings, and the menus' *(inferred)* |

## In Reluva

Not read yet: [phase 2](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** the files.
- **How it was checked:** each file walked at its top level and in its
  nested levels, with no chunk running past its parent and each file
  ending where its `ucfb` chunk does. All 44 of `mission.lvl`'s levels
  have their script's name for their hash; 49 more have the name of a
  class they hold.

## Open questions

- The insides of the kinds of chunk without a page.
