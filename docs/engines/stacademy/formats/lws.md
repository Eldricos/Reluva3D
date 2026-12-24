# Star Trek: Starfleet Academy: scenes (`.LWS`)

> **Status:** partial · **Code:** `src/engines/stacademy/formats/scenes.h` · **Checked on:** English 1.00, all 614 files · **Confidence:** published unless marked

## Overview

How [models](lwo.md) go together into a ship or object, and move: LightWave
3D's scenes, version 1. `<ship>_DEF.LWS` in `HIGH` is the ship near, in
`LOW` far off. Others beside them have only points, on the ship where its
weapons and systems are: `_PHA` phasers, `_PHO` photons, `_WRP` warp drive
*(inferred)*, going by the names.

## Layout

Text, a word and its values on each line. `LWSC` and `1` are the first two.
Of the rest, those read:

| Line | Meaning |
|---|---|
| `FirstFrame`, `LastFrame`, `FramesPerSecond` | Its time |
| `LoadObject` | A model, by where it was on the artist's disk; the game's is in `OBJ` beside the scene |
| `AddNullObject` | A point, by a name |
| `ObjectMotion` | On the next lines: 9; how many keys; then for each its 9 values, and its frame with four numbers for how it's reached |
| `ParentObject` | The object it hangs from, counted from 1 |

The 9 values are the place (3), heading, pitch and bank in degrees, and the
size each way (3). A point is made larger, then turned by bank, pitch and
heading, then moved; then the same for what the object hangs from.

The lights and camera, which come last, are LightWave's own.

## In Reluva

`readScene`, and `loadObjectModel` for the whole object at a frame. Between
keys it goes in a straight line, where LightWave goes in a curve
([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)).

## Sources and checks

- **Where the facts come from:** the files, and NewTek's published
  description. The program reads them near 0x43967b.
- **How it was checked:** every file read; ships looked at whole.

## Open questions

- 11 models that scenes name aren't in the archives: the rocks `AST0` to
  `AST9`, of which the game uses later ones, and one of `ASHP`'s.
- How the program goes between keys.
