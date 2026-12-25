# Commander Keen: what's in episodes 4 and 5's programs (`KEEN4E.EXE`, `KEEN5E.EXE`)

> **Status:** partial · **Code:** `src/engines/keen/galaxy/program.cpp`, `src/engines/keen/galaxy/huffman.cpp` · **Checked on:** the two programs of release 1.4 · **Confidence:** confirmed unless marked

## Overview

The three data files can't be read without their programs, which say where
each part of them is and how to unpack it. Reluva reads that from the
player's program once it's [unpacked](../../../common/lzexe.md), at places
known for release 1.4 alone.

## Layout

Places are in the unpacked program without its MZ header.

| What | Episode 4 | 5 |
|---|---|---|
| Size | 251,712 | 254,832 |
| `EGAGRAPH`'s offsets | 0x21080, 4,751 parts | 0x21fc0, 4,931 |
| `EGAGRAPH`'s dictionary | 0x358f6 | 0x362c4 |
| `GAMEMAPS`' offsets, and the tiles' table | 0x24830 | 0x25990 |
| `AUDIO`'s offsets | 0x20df0, 162 parts | 0x21c80, 206 |
| `AUDIO`'s dictionary | 0x354f6 | 0x35ec4 |
| The [screen shown at the start](text-screens.md) | 0x1fe40 | 0x20cd0 |
| The data segment | 0x2ee70 | 0x30340 |
| Random numbers, 256 bytes | 0x1ed32 | 0x1fcd2 |

### Offsets

- **`EGAGRAPH`:** 3 bytes for each part, and one more for the file's end.
  FFFFFFh is a part that isn't there; the one before it ends where the next
  that's there begins.
- **`AUDIO`:** 4 bytes for each part, and one more for the end. They aren't
  in order everywhere ([why](galaxy-audio.md#layout)).
- **`GAMEMAPS`:** the word that marks a run (ABCDh), then 4 bytes for each of
  100 levels, 0 for one that isn't there; the tiles' table follows, at
  0x192.

### Dictionaries

Huffman's packing: 255 nodes of two words, one for a bit that's 0 and one for
1. A word below 256 is a byte unpacked; any other is a node, 256 on. It
starts from node 254, with each byte's bottom bit first. A node only leads to
earlier ones.

### The tiles' table

Nine lists of a byte for each tile, the back layer's two, then the front's
seven:

| List | What |
|---|---|
| back 1 | how many of the game's ticks it shows before it changes, 0 for never |
| back 2 | how much further on the tile it changes to is, or back |
| front 1 to 4 | what stops an object from the top, right, bottom and left: 0 for nothing, others for [slopes and the like](../systems/galaxy-steps.md#clipping) |
| front 5 | as back 2 |
| front 6 | [what it does to Keen](../systems/galaxy-keen.md#what-tiles-do); the top bit draws it in front of the sprites |
| front 7 | as back 1 |

### Episode 4's data

Places in its data segment, for what the game plays by. Its words are found
one by one in `src/engines/keen/galaxy/episode4/words.cpp`.

| Place | What |
|---|---|
| 0x0396 | the song of each level, a word each; −1 for none |
| 0x098C on | the [states](../systems/galaxy-steps.md#states), 30 bytes each |
| 0x18F4 | the levels' names, a far pointer each |
| 0x1958 | what's said on the way into each, the same |
| 0x3BD8, 0x3CD8 | the names of keys |
| 0x43C4 | the first high scores |

## In Reluva

`Program::load` finds the release by the program's size once unpacked, and
says when it's one it doesn't know. The tables are checked as they're read: a
dictionary that could go round for ever, or offsets that go backwards where
they shouldn't, are errors.

## Sources and checks

- **Published:** ModdingWiki's pages on
  [EGAGRAPH](https://moddingwiki.shikadi.net/wiki/EGAGraph_Format),
  [the tiles' table](https://moddingwiki.shikadi.net/wiki/Keen_4-6_Tileinfo_Format)
  and [Huffman's packing](https://moddingwiki.shikadi.net/wiki/Huffman_Compression),
  for the layouts. The places are this CD's, found by looking for them.
- **Checked:** every part of the three files unpacks to just the size it
  states. `keen.unit.galaxy` covers a small dictionary and made-up programs;
  the game-files tests keep a digest of the tables.
