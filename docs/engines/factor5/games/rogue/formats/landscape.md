# Rogue Squadron 3D: the landscape (`hmp`, `_TEX`, `_TEXT`)

> **Status:** decoded · **Code:** `src/engines/factor5/formats/landscape.cpp` · **Checked on:** English 1.3, all 20 levels · **Confidence:** confirmed unless marked

## Overview

Each level's ground, in `data/level/`: `lv_N/hmp` its heights,
`lv_N_TEXT` its textures, and `lv_N_TEX` a list that goes with them.

## Layout

### Heights (`hmp`)

| Offset | Size | Field |
|---|---|---|
| 0 | 12 | 0 |
| 12 | 12 | What a step is worth: across, up and along, as floats. 0.5 across and along in all |
| 24 | 2 | How many different tiles |
| 26 | 2 | How many textures |
| 28 | 4 | Where the tiles are |
| 32 | 4 | Where the lights are |
| 36 | 2 | The map's width in tiles |
| 38 | 2 | Its length |
| 40 | 2 each | The map: each place's tile, by rows |

**A tile** (30 bytes): 2 of its texture's number, a 0, its lowest and
highest height, then 5 rows of 5 heights, all signed bytes. Neighbours
share their edge, so a tile is 4 steps wide.

**Lights:** 4 bytes how many, 8 more, then 32 bytes each: three floats of
colour and one unknown, then four of its place *(inferred, from their
values)*.

### Textures (`_TEXT`)

2,096 bytes each: 64 by 64 pixels of 4 bits, then their 16 colours, red,
green, blue. A tile's texture covers it once, its rows running against
the heights': the first is along the tile's last row of heights.

### The list (`_TEX`)

4 bytes for each entry, ended by `0xFFFF`. It has as many entries as the
level has textures, in some levels a few more. What the numbers are isn't
known.

## In Reluva

`factor5::parseLandscape`, `parseLandscapeTextures` and
`parseTextureList`. The data viewer's *Landscapes* page draws a level from
above, with its [objects](dat.md) marked, and *Landscape Textures* shows
the textures.

## Sources and checks

- **Where the facts come from:** the files' bytes.
- **How it was checked:** neighbouring tiles agree on the heights of the
  edge they share. Which way the textures lie was measured, not judged by
  eye alone: of the eight ways, this one has the smallest step in colour
  across tiles' edges in the five levels tried. Each landscape was looked
  at, and the objects of three stand where its ground has room for them.
  `factor5.unit.formats` reads files built in the test.

## Open questions

- What `_TEX` numbers, and why some levels have more than their textures.
- The lights' fields.
