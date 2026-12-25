# Dark Forces: archives (`.gob`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/archives.cpp` · **Checked on:** the four archives of the copy at hand (1,484 files) · **Confidence:** confirmed unless marked

## Overview

Most of the game's data is in four archives beside the program:

| Archive | Files | What |
|---|---|---|
| `DARK.GOB` | 165 | Levels, models, paths, palettes, fonts, lists and messages |
| `SOUNDS.GOB` | 302 | Sounds (`.VOC`) and music (`.GMD`) |
| `TEXTURES.GOB` | 894 | Pictures (`.BM`), and one colormap |
| `SPRITES.GOB` | 123 | Sprites (`.WAX`, `.FME`) |

`DARK.GOB`'s count is of the copy with changed levels
([game-files.md](../systems/game-files.md#a-copy-with-changed-levels)); the
other three are the release's own. A player's levels come in a `.gob` of
the same kind. Jedi Knight's archives have the same ending and another
layout: theirs begin `GOB `, with a blank.

## Layout

### Header

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `GOB` and a line feed (`0x0a`) |
| 4 | 4 | Where the index is |

### Index

A count (4 bytes), then that many entries of 21 bytes. It's the last thing
in the archive, after the files.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Where the file starts, from the archive's start |
| 4 | 4 | Its size |
| 8 | 13 | Its name, 8 letters, a dot and 3, ended by a 0 |

Names are in capitals or small letters, as each was made. There are no
folders.

## Behaviour

Where a file in an archive comes in the order the program looks for one is
in [game-files.md](../systems/game-files.md#finding-a-file).

## In Reluva

- `GobArchive` (`src/engines/jedi/formats/archives.h`) reads the index, and
  each file from the archive when it's asked for. An index or a file that
  runs past the archive's end is refused.
- `GameFiles` (`src/engines/jedi/game_files.h`) opens the four, and a
  player's, and finds a name as the program does.
- Verify Game Files opens each archive of a release it doesn't know.
- `reluva-tool jedi list <archive>` lists the files, and
  `reluva-tool jedi extract <archive> <name> <out>` writes one out.

## Sources and checks

- **Where the facts come from:** the archives, read byte by byte, and
  the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** every file of the four read by its kind's reader
  (`reluva-tool jedi formats`); and `jedi.unit.archives`, on archives made
  in the test: whole, cut short at each byte, and damaged.
