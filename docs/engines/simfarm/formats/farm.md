# SimFarm: a farm (`.SSM`, `.SFM`)

> **Status:** partial · **Code:** `src/engines/simfarm/formats/farm.cpp` · **Checked on:** 1.0c for Windows, English: the eight scenarios and a saved game · **Confidence:** confirmed unless marked

## Overview

A scenario, `SCEN0.SSM` to `SCEN7.SSM`, and a game the player saves,
`*.SFM`, are the same: 139,072 bytes, with no headings in them. What's worked out is the land, its schedule and its crops.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0x9b04 | 47,040 | The schedule: 240 by 98 numbers, 16-bit, in the form of `SCHEDUAL.HIS`, which has nine tenths of the same bytes as two of the scenarios |
| 0x152c4 | 46,080 | [The land](#the-land): 96 by 96 tiles, 5 bytes each |
| 0x21193 | 224 | The names of the 16 crops loaded, 14 bytes each, ended by a zero: `corn.crp` |

### The land

The tiles go down each column, from the left one. Each is:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | The ground: a tile in the low 10 bits, flags above them |
| 2 | 2 | What stands on it: a picture in the low 11 bits, or 0, and flags above them |
| 4 | 1 | Not known; from 1 up |

**The tiles** are 16x16, in the program's bitmap `WTILE` (640x544), 40 to a
row.

- **From 688 to 815** they're the loaded crops' instead: eight for each, in
  the order of the names, its [pictures as it grows](crp.md#layout).
- **What stands on the ground,** animals, machines, hay and drums, is
  numbered from 848 to 1,047. Its picture is the tile 32 on from its number,
  and its mask the one 200 on from that: the ground shows where the mask is
  white and the picture black.

## In Reluva

The game's own program reads and writes it as it runs. Reluva reads it only
for its [data viewer](../README.md#the-data-viewer), which draws the whole
farm.

## Sources and checks

- **Where the facts come from:** the eight files compared, with throwaway
  scripts, and the program's bitmaps.
- **How it was checked:** the scenarios were drawn. One was laid over
  pictures of the *Edit* window in the running game: at the best of all
  places on all eight farms, 95 to 99% of the dots looked at are the same, and
  the best on any other farm is 66%. What differs is what moves, and the
  game's signs over fields. Objects were checked by eye alone: animals in
  pens, cars on roads.

## Open questions

- The first 0x9b04 bytes, and what follows the land but for the crops'
  names: the money, the date, the prices, the fields and the machines are
  among them.
- The flags, and the last byte of each tile.
