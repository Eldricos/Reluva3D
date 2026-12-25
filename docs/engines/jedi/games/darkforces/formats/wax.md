# Dark Forces: animated sprites (`.wax`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/sprite.cpp` · **Checked on:** all 65 in the copy at hand · **Confidence:** confirmed unless marked

## Overview

A thing that moves, and is seen from any side: the enemies, explosions,
shots and moving scenery. The levels' `SPRS` name them ([o.md](o.md)). 64 are
in `SPRITES.GOB` and `CRIX.WAX` is in `DARK.GOB`.

A sprite has *actions* (walking, attacking, dying); each action a
*sequence* for each of 32 sides; each sequence its *frames*; and each frame
a *picture*, which frames share.

## Layout

Every place given is counted from the file's start. Of a list of 32 places
the used ones come first, and the rest are 0.

### Header

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Version: `0x11000`, or `0x10000` in two files |
| 4 | 4 | How many sequences |
| 8 | 4 | How many frames |
| 12 | 4 | How many pictures |
| 16 | 16 | 0 |
| 32 | 128 | Where each action is, up to 32 |

The three counts include parts that no action uses, so they may be more
than are found by following the places.

### Action

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | How wide it's drawn: 65536 for its own size |
| 4 | 4 | How tall |
| 8 | 4 | Frames a second |
| 12 | 16 | 0 |
| 28 | 128 | Where the sequence for each of 32 sides is |

### Sequence

| Offset | Size | Field |
|---|---|---|
| 0 | 16 | 0 |
| 16 | 128 | Where each frame is, up to 32; the most seen is 31 |

### Frame and picture

As in an `.fme`: [the frame](fme.md#frame), whose picture may be anywhere in
the file, and [the picture](fme.md#picture).

## Behaviour

**Size.** 10 pixels go to a distance of 1 (`0x4bb90`). A frame's place, left of
the object and up from it, is made larger or smaller by the first action it's
found in, and its own size by the file's first action, whichever action it's in.
Which side is seen, and how it's lit, is in
[drawing.md](../systems/drawing.md#sprites).

Files have 1, 2, 4, 13 or 14 actions. An enemy's are, by number
*(published)*:

| Action | What |
|---|---|
| 0 | Moving |
| 1 | Attacking |
| 2 | Dying of a punch |
| 3 | Dying of a shot |
| 4 | Lying dead |
| 5 | Standing still |
| 6 | After its first attack |
| 7, 8 | A second attack, and after it |
| 12 | Hurt |
| 13 | Particular to the enemy |

The first side is the front, and the sides go round from there: the ninth
shows a soldier facing left, the seventeenth its back.

## In Reluva

- `parseSprite` (`src/engines/jedi/formats/sprite.h`) reads one, each part
  once however often it's pointed to.
- The data viewer's *Sprites* page shows an action's frames from any side,
  with a cross at the object's place.
- `toSceneSprite` (`src/engines/jedi/world/scene.h`) makes of it what's drawn.
- `reluva-tool jedi formats <install> wax` reads them all.

## Sources and checks

- **Where the facts come from:** the files; `DARK.EXE` at the address given; and
  the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** every file read, and soldiers looked at in the
  viewer from several sides and in several actions; and
  `jedi.unit.pictures`, on a sprite made in the test: whole, cut short at
  each byte, and damaged.

## Open questions

- What actions 9 to 11 are for, and what the two versions differ in.
