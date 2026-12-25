# Commander Keen: what's in episodes 1 to 3's programs (`KEEN1.EXE` to `KEEN3.EXE`)

> **Status:** decoded · **Code:** `src/engines/keen/vorticons/program.cpp` · **Checked on:** the three programs of release 1.31 · **Confidence:** confirmed unless marked

## Overview

The programs hold tables and texts that the data files need or lack. Reluva
reads them from the player's program once it's
[unpacked](../../../common/lzexe.md), at places known for release 1.31 alone.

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
| The data segment | 0x13050 | 0x17780 | 0x19820 |

### The tiles' table

Six lists, one after another, of a number (i16) for each tile:

| List | What |
|---|---|
| 1 | how many pictures it moves through: 1, 2 or 4, this tile and those after it |
| 2 | [what it does to who touches it](../systems/vorticons-tiles.md#behaviours) |
| 3 to 6 | whether it stops who meets its top, right, bottom and left; for the top also [what it's like to stand on](../systems/vorticons-keen.md#walking) |

Episode 3's table is for 91 more tiles than its `EGAHEAD` has.

### Words

Menus, windows and messages are strings in the data segment, each ended by a
0, with a 0Ah where a line ends. A window's lines are strings one after
another. In Reluva's code `words.h`, and each episode's own `words.h` and
`episode.cpp`, have the place of each and what it's for, never what it says.

A few tables are there too. Places are in the data segment, numbers are i16:

| What | Episode 1 | 2 | 3 |
|---|---|---|---|
| A letter for each key, by its scan code | 0x244e | 0x23ae | 0x24aa |
| The ship's moves in [the ending](../systems/vorticons-menus.md#the-ending), pairs of pixels | 0x292e, 0x296a, 0x2a16 | none | none |
| The pictures of a blast as [the earth explodes](../games/keen2/systems/weapons.md#the-button) | none | 0x2756 | none |
| Nine blasts' columns, rows and when each starts | none | 0x27f4, 0x2806, 0x2818 | none |

### Random numbers

What the two [makers](../systems/vorticons-steps.md#random-numbers) start from
is in the data segment:

| What | Episode 1 | 2 | 3 |
|---|---|---|---|
| The table, 256 bytes | 0x5159 | 0x5135 | 0x5385 |
| The adding one's 17 words | 0x5281 | 0x525d | 0x54ad |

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
  The game-files tests keep a digest of them. The words were compared with the
  original's screens, window by window.
