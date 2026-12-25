# Commander Keen: what's in episodes 4 and 5's programs (`KEEN4E.EXE`, `KEEN5E.EXE`)

> **Status:** partial · **Code:** `src/engines/keen/galaxy/program.cpp`, `src/engines/keen/galaxy/huffman.cpp` · **Checked on:** the two programs of release 1.4 · **Confidence:** confirmed unless marked

## Overview

The three data files can't be read without their programs, which say where
each part of them is and how to unpack it. Reluva reads that from the
player's program once it's [unpacked](../../../common/lzexe.md), at places
known for release 1.4 alone. The menus, messages and other tables come with
the games' playing.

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
| front 1 to 4 | what stops Keen from the top, right, bottom and left *(published)*: 0 for nothing, others for slopes and the like |
| front 5 | as back 2 |
| front 6 | what it does; the top bit draws it in front of the sprites *(published)* |
| front 7 | as back 1 |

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

## Open questions

- What each number in the front tiles' lists does: for phases 6 and 7.
