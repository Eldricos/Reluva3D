# Star Wars Battlefront: the container (`.lvl`, `.bnk`, `.mvs`)

> **Status:** decoded · **Code:** `src/engines/zero/formats/ucfb.cpp` · **Checked on:** English 1.0, all 141 files · **Confidence:** confirmed unless marked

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
in the size. A file is one `ucfb` chunk, which ends with the file.

### Which chunks hold chunks

A chunk doesn't say whether it holds data or chunks: that goes by its tag.
Three tags do either:

- `INFO` holds chunks in a map's `inst`, `regn`, `BARR` and `Hint`.
- `DATA` holds chunks in a shadow's `CSHD`.
- An animation's `BIN_` holds one `FFAZ` chunk and then 2 bytes more, if
  it starts with that tag. They are zero in 24 of the 52 files, and look
  like leftovers in the others *(inferred)*. The tags inside are spelt
  backwards (`LEKS`, `EZIS`).

### Nested levels

A `lvl_` chunk (149 of them, in `mission.lvl`, `SIDE/` and `Sound/`)
starts with 8 bytes before its chunks:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | The level's name, hashed: in `mission.lvl`, its script's |
| 4 | 4 | The size of what follows: the chunk's, less 8 |

### Hashed names

Many names are kept as 32-bit hashes: FNV-1a (start 0x811c9dc5, multiplier
0x01000193) of the name, with bit 0x20 set in each character, so that
capitals don't matter. Setting it also turns `_` into 0x7f and `\` into
`|`. The sound and film files use them as tags, and the classes for their
[properties' names](classes.md#the-properties-names). A name can be
checked against its hash but not had back from it.

A hashed tag can look like letters: `Stream`'s is `emo_`. Three tags'
names aren't known:

| Tag | Where |
|---|---|
| 0x5e262256 | Around a `SampleBank`, in `Sound/` and `core.lvl` |
| 0x2f1f7060, and in it 0xf9f40518 | Around the films in `shell.mvs` |

### What the chunks hold

At the top level of all the files but the sounds and films, not counting
what the nested levels hold:

| Tag | Count | Holds |
|---|---|---|
| `tex_` | 2,255 | A [picture](textures.md) |
| `modl`, `skel`, `gmod` | 1,213, 899, 831 | A [model](models.md), its skeleton, and which of its models is drawn at which distance *(inferred)* |
| `coll`, `prim` | 653, 279 | Collision: a mesh in a tree, and simple shapes *(inferred)* |
| `entc`, `expc`, `wpnc`, `ordc` | 750, 25, 12, 10 | [Classes](classes.md) |
| `fx__` | 205 | An effect |
| `scr_` | 107 | A [script](scripts.md) |
| `zaa_`, `zaf_` | 17, 20 | [Animations](animations.md), and skeletons for them *(inferred)* |
| `SHDR` | 26 | A kind of material's shaders, in Direct3D 9 bytecode |
| `wrld`, `tern`, `sky_`, `bnd_`, `prp_` | 21, 21, 21, 18, 16 | A map's [objects](worlds.md), [terrain](terrain.md), sky, bounds and foliage *(inferred)* |
| `PATH`, `plan` | 21, 21 | A map's paths, and the hubs and connections the computer's soldiers go by *(inferred)* |
| `Locl`, `font` | 6, 5 | [Text by language, and fonts](texts.md) |
| `load`, `mcfg` | 1, 1 | [The loading screen's settings](../systems/loading.md), and [the films'](movies.md#what-plays-mcfg) |

## In Reluva

`UcfbReader` goes through the chunks of a file or of a chunk that holds
others, and `holdsChunks` says which do. `reluva-tool zero chunks` lists a
file's, and `reluva-tool zero check` reads every one. `Catalog` lists
what a whole game's files hold, by kind and name.

## Sources and checks

- **Where the facts come from:** the files.
- **How it was checked:** `reluva-tool zero check` reads all 141 files,
  890,423 chunks of 136 kinds, down to the last that holds others, with
  none cut short or running past its parent. All 44 of `mission.lvl`'s
  levels have their script's name for their hash; 49 more have the name of
  a class they hold. The unit tests (`zero.unit.ucfb`) read files built
  for them, broken ones too.

## Open questions

- The insides of the kinds of chunk without a page.
