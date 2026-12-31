# Mini Golf Master 2: sprites (`.SPR`)

> **Status:** decoded · **Code:** `src/engines/lithtech/formats/texture.cpp` · **Checked on:** the English release, all 18 · **Confidence:** confirmed unless marked

## Overview

A list of textures shown one after another. 13 of the 18 have only one,
such as those of water and lava.

## Layout

Little-endian. A text is a 16-bit length, then its letters.

| Size | Field |
|---|---|
| 4 | How many textures |
| 4 | How many are shown a second *(inferred)* |
| 12 | 0 |
| texts | Each texture's path in the archive |

The 18 name 45 textures, and only 9 of those are in the archive, one each
of nine kinds of water, lava and the like. The rest are leftovers
*(inferred)*.

## In Reluva

- `readSprite` (`formats/texture.cpp`).
- **Data viewer:** the Sprites page plays each, and names the textures that
  are missing.
- `reluva-tool lithtech sprites <archive>` reads every one.

## Sources and checks

- **Where the facts come from:** the files, compared with each other.
- **How it was checked:** all 18 read to the last byte, and gone through in the
  viewer.

## Open questions

None known.
