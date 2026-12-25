# Commander Keen: episodes 4 and 5's levels (`GAMEMAPS`)

> **Status:** decoded · **Code:** `src/engines/keen/galaxy/maps.cpp`, `src/engines/keen/rlew.cpp` · **Checked on:** the two games' 35 levels, release 1.4 · **Confidence:** confirmed unless marked

## Overview

All the levels in one file, as id Software's level editor wrote it. Level 0
is the map the others are entered from. Episode 4 has 20 and episode 5 has
15; episode 5's numbers skip 14. Where each is, is in the
[program](galaxy-program.md).

## Layout

The file starts with `TED5v1.0`. A level's header:

| Offset | Type | What |
|---|---|---|
| 0 | u32 × 3 | where its three layers are in the file |
| 12 | u16 × 3 | how many bytes each has |
| 18 | u16, u16 | width and height, in tiles |
| 22 | 16 characters | its name |

A layer is packed twice.

- **Repeats,** unpacked first: the size (u16, in bytes), then words. A word
  whose top byte is A7h or A8h stands for words already unpacked, as many as
  its bottom byte. After A7h comes a byte, how many words back they are; after
  A8h a word, how many from the start. With a bottom byte of 0, it's a
  word that just looks so: the next byte is its own bottom one.
- **Runs:** the size (u16), then words, where ABCDh, a count and a word stand
  for that many of the word.

Unpacked, a layer has a word for each tile, rows from the top:

| Layer | What |
|---|---|
| 1 | the back's tiles |
| 2 | the front's tiles, 0 for none, drawn over the back's |
| 3 | what's there: creatures, things to take, where doors lead |

The third's numbers are what starts where, in [episode
4](../games/keen4/systems/creatures.md#numbers-in-a-level) and in
[5](../games/keen5/systems/creatures.md#numbers-in-a-level), and where a door
or a switch leads. The maps have numbers of their own:
[4's](../games/keen4/systems/map.md#numbers),
[5's](../games/keen5/systems/map.md#numbers).

## In Reluva

`readMaps` reads every level. One whose layers don't unpack to its size is an
error. The data viewer draws a level with its third layer's numbers on it
(**N**).

## Sources and checks

- **Published:** ModdingWiki's pages on
  [GAMEMAPS](https://moddingwiki.shikadi.net/wiki/GameMaps_Format) and [Carmack
  compression](https://moddingwiki.shikadi.net/wiki/Carmack_compression), the
  packing by repeats.
- **Checked:** all 35 unpack to just their sizes, and look right drawn
  whole. `keen.unit.galaxy` covers both packings and a made-up file; the
  game-files tests keep a digest of each level.
