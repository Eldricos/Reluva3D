# Commander Keen: episodes 1 to 3's full pictures (`FINALE`, `PREVIEW2`, `PREVIEW3`)

> **Status:** decoded · **Code:** `src/engines/keen/vorticons/screen.cpp` · **Checked on:** five files, release 1.31 · **Confidence:** confirmed unless marked

## Overview

Pictures as large as the screen: each game's ending, and in episode 1 one of
each of the other two games.

## Layout

The size unpacked (u32), 32,768, then bytes packed as runs:

| First byte | What follows |
|---|---|
| 80h and up | that less 7Fh bytes, as they are |
| below 80h | one byte, to be repeated that plus 3 times |

Unpacked, it's four [planes](../../../common/graphics/ega.md) of 8,192 bytes:
320 × 200 pixels in the first 8,000 of each, and nothing to be seen in the
rest.

The files aren't cut to fit:

- The last run of `PREVIEW2` and `PREVIEW3` goes up to 9 bytes past the size
  stated.
- `FINALE` has 10 to 28 bytes of something else after the picture, in all
  three games.

## In Reluva

`readScreen` drops what a last run gives beyond the size, and lets up to 31
bytes follow. Anything more, or less, is an error, so that a damaged file is
still noticed.

## Sources and checks

- **Published:** ModdingWiki's page on
  [this packing](https://moddingwiki.shikadi.net/wiki/Commander_Keen_1-3_RLE_compression).
- **Checked:** the five pictures, by eye. `keen.unit.vorticons` covers runs,
  spare bytes and files cut short; the game-files tests keep a digest of
  each.
