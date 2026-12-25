# Dark Forces: the list of briefings (`BRIEFING.LST`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/lists.cpp` · **Checked on:** the one in `DARK.GOB` · **Confidence:** layout confirmed; what the program does with it from the code unless marked

## Overview

What's shown before each level.

## Layout

In `DARK.EXE`: `0x1a560`. Lines are read as a level's are
([lev.md](lev.md#layout)). `BRF 1.0`, `BRIEFS` n, then a level a line:

| Part | What *(published)* |
|---|---|
| `LEV:` | The level's name, as its files have it |
| `LFD:` | The archive ([lfd.md](lfd.md)) |
| `ANI:` | The `ANIM` in it that is the background |
| `PAL:` | The `PLTT` in it |

`DARK.GOB`'s says 14 and has 15 lines. The program reads as many as the
count, so the last is never seen.

## In Reluva

`parseBriefings` (`src/engines/jedi/formats/lists.h`) reads it. The data
viewer's *Texts* page shows it, and `reluva-tool jedi formats <install> lst`
reads it. How a briefing is shown is in
[menus.md](../systems/menus.md#the-briefing).

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the address given; the file;
  and the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** the file read; and `jedi.unit.texts`, on one made
  in the test, whole, without each of its lines, and damaged.
