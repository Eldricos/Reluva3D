# Commander Keen: episodes 1 to 3's levels (`LEVEL01` to `LEVEL90`)

> **Status:** decoded · **Code:** `src/engines/keen/vorticons/level.cpp`, `src/engines/keen/rlew.cpp` · **Checked on:** the three games' 57 levels, release 1.31 · **Confidence:** confirmed unless marked

## Overview

A file to a level: a layer of tiles, and one of what stands on them. 1 to
16 are the levels, 80 the map they're entered from. 81 and 90 are stages for
the game's own scenes:

- **`LEVEL90`** is a row of screens side by side, the background of
  [the title's pages](../systems/vorticons-menus.md#before-a-game).
- **`LEVEL81`** is the ending's: space in [episode
  1](../systems/vorticons-menus.md#the-ending) and [episode
  2](../games/keen2/systems/weapons.md#the-ending), and in [episode
  3](../games/keen3/systems/mortimer.md#the-ending) where Keen gets his medal.

## Layout

The size unpacked in bytes (u32), then words packed as runs: FEFEh, a count
and a word stand for that many of the word, and any other word for itself.

Unpacked, it starts with 16 words, then the layers, a word to a tile, rows
from the top:

| Word | What |
|---|---|
| 0, 1 | width and height, in tiles |
| 2 | how many layers: 2 |
| 7 | bytes in a layer, a multiple of 16 |
| 3, 4 | 0 |
| 5, 6 | 40 or 80, and 24, 25, 34 or 42: what they're for isn't known |
| 8 to 15 | not used: whatever the level editor had there *(inferred)* |

- **The first layer** has each tile's number, in `EGALATCH`
  ([graphics](vorticons-graphics.md)) and in the program's
  [table](vorticons-program.md).
- **The second** has 0 for nothing, or what's there: a creature (episode
  [1's](../systems/vorticons-creatures.md#numbers-in-a-level),
  [2's](../games/keen2/systems/creatures.md#numbers-in-a-level),
  [3's](../games/keen3/systems/creatures.md#numbers-in-a-level)), what
  [a switch](../systems/vorticons-tiles.md#switches) works, or on the
  [map](../systems/vorticons-map.md#whats-on-it) a level's way in.

Each layer is filled up to its size with words that aren't on the level.

## In Reluva

`readLevel` gives the size and the two layers without what fills them up. A
level whose sizes don't agree with each other, or with how much there is, is
an error. The data viewer draws a level with its second layer's numbers on
it (**N**).

## Sources and checks

- **Published:** ModdingWiki's page on
  [the levels](https://moddingwiki.shikadi.net/wiki/Commander_Keen_1-3_Level_format).
- **From the code:** the runs' mark (0x7881 in episode 1).
- **Checked:** all 57 unpack to just the size they state. A screen of each
  game's map, taken in DOSBox, matches Reluva's drawing of `LEVEL80` pixel for
  pixel, but for Keen himself. The rest were looked at, drawn whole.
  `keen.unit.vorticons` covers the runs and the sizes, and the game-files
  tests keep a digest of each level.
