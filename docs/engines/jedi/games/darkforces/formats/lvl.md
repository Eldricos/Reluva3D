# Dark Forces: the list of levels (`JEDI.LVL`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/lists.cpp` · **Checked on:** the one in `DARK.GOB` · **Confidence:** layout confirmed; what the program does with it from the code unless marked

## Overview

The game's 14 levels in order, with the names the player sees.

## Layout

In `DARK.EXE`: `0x1900e`. `LEVELS` n, then a level a line, its parts between
commas:

| Part | What |
|---|---|
| 1 | The name to show, which may have blanks |
| 2 | The name of its files, without an ending: `SECBASE` for `SECBASE.LEV`, `.O`, `.INF`, `.GOL`, `.PAL` and `.CMP` |
| 3 | Folders on a developer's machine; not used *(published)* |

There are no comments in this kind of file.

## In Reluva

`parseLevelList` (`src/engines/jedi/formats/lists.h`) reads it, leaving the
folders out. The data viewer's *Texts* page shows it, and
`reluva-tool jedi formats <install> lvl` reads it.

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the address given; the file;
  and the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** all 14 levels it names are there, with the files
  it says; and `jedi.unit.texts`.
