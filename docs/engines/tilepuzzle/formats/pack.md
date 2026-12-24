# Tile Puzzle: a game's list of levels (`game.pack`)

> **Status:** decoded · **Code:** `src/engines/tilepuzzle/formats/pack.h` · **Confidence:** Reluva's own

## Overview

A game is a folder with a `game.pack` in it: the game's title, its author,
and its levels in the order they're played. The editor writes it, and it can
be changed in any text editor.

| In the folder | What |
|---|---|
| `game.pack` | This file |
| `levels/` | The [levels](level.md), where the editor puts new ones |
| `tiles.png` | The game's [own pictures](tiles.md), if it has any |
| `icon.png` | Its icon in the launcher, if it has one |

## Layout

Text, in UTF-8. Empty lines and lines that start with `//` are skipped. The
editor doesn't keep those lines when it saves.

```text
tilepuzzle pack 1
title: The Sunken Temple
author: The Reluva contributors
level: levels/01-first-steps.txt
level: levels/02-stepping-stones.txt
```

| Line | What |
|---|---|
| `tilepuzzle pack 1` | Has to be the first line |
| `title:` | The game's title, on its title screen and in the launcher |
| `author:` | Who made it, on its title screen; may be empty |
| `level:` | A level's file, from the folder, with `/` between its parts. At least one; none twice; never outside the folder |

## Behaviour

- A player's progress goes by a level's file name, so moving a level in the
  list keeps it, and renaming its file loses it.
- A level taken off the list in the editor keeps its file.

## In Reluva

`Pack` reads and writes it. `reluva-tool tilepuzzle new <folder> [title]`
makes a new game, and `reluva-tool tilepuzzle check <game folder>` reads a
whole one and says what's wrong with it.

## Sources and checks

- **Where the facts come from:** the format is this engine's own.
- **How it was checked:** `tilepuzzle.unit.formats` writes games and reads
  them back, and reads ones with mistakes.
