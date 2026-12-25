# Commander Keen: what's in episodes 1 to 3's programs (`KEEN1.EXE` to `KEEN3.EXE`)

> **Status:** partial · **Code:** `src/engines/keen/vorticons/program.cpp` · **Checked on:** the three programs of release 1.31 · **Confidence:** confirmed unless marked

## Overview

The programs hold tables and texts that the data files need or lack. Reluva
reads them from the player's program once it's [unpacked](../../../common/lzexe.md),
at places known for release 1.31 alone. This page has those read so far; the
menus, messages and other tables come with the games' playing.

## Layout

Places are in the unpacked program without its MZ header.

| What | Episode 1 | 2 | 3 |
|---|---|---|---|
| Size | 99,972 | 118,160 | 127,104 |
| The tiles' table | 0x130f8, 611 tiles | 0x17828, 689 | 0x198c8, 715 |
| The [screen shown on leaving](text-screens.md) | 0x12080 | 0x11780 | 0x12ac0 |
| [Sounds](vorticons-sounds.md) | a file | 0x12730 | 0x13a70 |
| Help | a file | 0x15bc0 | 0x179d0 |
| Story | a file | 0x16ac0 | 0x18bd0 |
| Ending | a file | 0x15840 | 0x181a0 |
| Previews | a file | 0x163a0 | 0x184e0 |

### The tiles' table

Six lists, one after another, of a number (i16) for each tile:

| List | What |
|---|---|
| 1 | how many pictures it moves through: 1, 2 or 4, this tile and those after it |
| 2 | what it does: 0 for nothing *(published)* |
| 3 to 6 | whether it stops Keen from the top, right, bottom and left; from the top, what it's like to stand on as well *(published)* |

Episode 3's table is for 91 more tiles than its `EGAHEAD` has.

## In Reluva

`Program::load` finds the release by the program's size once unpacked. With
another size it says that it's a release Reluva doesn't know the places of.
It checks a few things that are at those places, so that a changed program
isn't read as if it were whole.

## Sources and checks

- **Published:** ModdingWiki's page on
  [the tiles' table](https://moddingwiki.shikadi.net/wiki/Keen_1-3_Tileinfo_format),
  for its layout; the places are this CD's, found by looking for it.
- **From the code:** the programs name each text and table where they use it.
- **Checked:** each table ends where the next thing in the program starts.
  The game-files tests keep a digest of them.

## Open questions

- What each number in the second list does: for phases 4 and 5.
