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
| `pieces/` | [Pieces of levels](level.md#pieces) that the editor keeps, to be put into others; the game does without them |
| `tiles.png` | The game's [own pictures](tiles.md), if it has any |
| `icon.png` | Its icon in the launcher, if it has one |
| `sounds/` | Its [own sounds](sounds.md#sounds), if it has any |
| `stories/` | The [stories](story.md) told between its levels, where the editor puts new ones |
| `music/` | Its [tunes](sounds.md#tunes), or wherever else in the folder they're kept |

## Layout

Text, in UTF-8. Empty lines and lines that start with `//` are skipped. The
editor doesn't keep those lines when it saves.

```text
tilepuzzle pack 1
title: The Sunken Temple
author: The Reluva contributors
music: music/title.mid
ending: stories/dawn.txt
hub: levels/hub.txt
chapter: The Upper Halls
music: music/halls.mid
level: levels/01-first-steps.txt
before: stories/arrival.txt
level: levels/02-stepping-stones.txt
music: none
chapter: The Lower Halls
needs: 2 silver
level: levels/24-the-lower-halls.txt
```

| Line | What |
|---|---|
| `tilepuzzle pack 1` | Has to be the first line |
| `title:` | The game's title, on its title screen and in the launcher |
| `author:` | Who made it, on its title screen; may be empty |
| `lives:` | How many [lives](../systems/play.md#lives) players start with, 1 to 99. Without the line there are none, and they can go back a move instead |
| `level:` | A level's file, from the folder, with `/` between its parts. At least one |
| `music:` | A [tune](#music): of the level, chapter or hub above it, else the game's |
| `before:` | A [story](story.md) told before the level above it |
| `after:` | One told once that level is beaten |
| `ending:` | The one told once every level is; anywhere in the file |
| `hub:` | The file of the [hub](#the-hub), if the game has one; anywhere in the file |
| `chapter:` | The title of a [chapter](#chapters): the levels after it are in it, up to the next one |
| `needs:` | What opens the chapter above it. Before the chapter's levels |

No file may be named twice, as a level, the hub or a story, nor be outside the folder,
be more than five folders deep, nor have a name longer than 250 bytes, its
folders' names among them. The case of a name's letters doesn't matter, unless
the folders on the way to it hold more than 2000 files.

### Music

A level without a tune of its own has its chapter's, and a chapter without one
the game's, which plays on the title and where chapters are picked too. `music:
none` stands for silence: a level under it has no tune though its chapter has
one.

### Chapters

| `needs:` | What it takes, in the whole game |
|---|---|
| `5 levels` | Levels beaten |
| `8 medals` | Levels with a [medal](../systems/play.md#medals) of any kind |
| `6 silver` | Levels with a silver medal or better |
| `4 treasures` | [Treasures](../systems/play.md#treasures) found |
| `3 gold` | Levels with a gold medal |
| None, or a number of 0 | Nothing: it's open from the start |

A game needn't have chapters, and levels may come before the first. How they
are played is in [play.md](../systems/play.md#chapters).

### The hub

A hub is a level that players walk through to the others, in place of the
lists ([play.md](../systems/play.md#the-hub)). It's written as
[any level is](level.md), with a level door for each of the others, but isn't
in the list of them: it has no number, chapter, story or progress. Its tune is
its own or the game's.

## Behaviour

- A level door in the hub goes by its level's file name too, whatever the case
  of its letters. One whose level isn't in the list any more leads nowhere.
- A player's progress goes by a level's file name, so moving a level in the
  list keeps it, and renaming its file loses it.
- A level, a hub or a story taken off the list in the editor keeps its file, as it
  was last saved.
- Tunes, sounds and stories that are missing or broken don't stop the game
  ([sounds.md](sounds.md#behaviour), [story.md](story.md#behaviour)); levels do.

### A game in one file

A game can be packed into one file, `<name>.tilepuzzle`, to send to someone: a
zip archive, as any zip program reads, its files stored as they are. It holds
what the game uses, under the same names as in its folder:

- `game.pack`, and the levels, stories and tunes it names;
- the stories' pictures and tunes;
- `tiles.png`, `icon.png` and the [sounds](sounds.md#sounds) with a name the
  game plays.

The rest of the folder stays out, such as pieces of levels, levels taken off the
list and notes. A file that's named but isn't there is left out, as it is when the
game is played.

Opening one makes a folder of it again, with those files and no others, whatever
else the archive has in it. So it can be a zip of a game's folder made by any
other program too, with the folder itself in front of the names or not. A file
in it may be 64 MB, as large as a [tune](sounds.md#tunes) can be, and all of
them 1 GB. If the game can't be played, for a level that's missing or broken,
it isn't added.

How to do both is in
[editor.md](../systems/editor.md#sending-a-game-to-someone).

## In Reluva

`packGame` and `unpackGame` (`src/engines/tilepuzzle/formats/packed_game.h`) make
one file of a game, and a folder of that.

`Pack` reads and writes it. A chapter is kept as where it starts in the list
of levels. `reluva-tool tilepuzzle new <folder> [title]`
makes a new game, and `reluva-tool tilepuzzle check <game folder>` reads a
whole one and says what's wrong with it, chapters that can't be opened among it.

## Sources and checks

- **Where the facts come from:** the format is this engine's own.
- **How it was checked:** `tilepuzzle.unit.formats` writes games and reads
  them back, and reads ones with mistakes; `tilepuzzle.unit.chapters` does so
  for chapters, and `tilepuzzle.unit.stories` for stories.
  `tilepuzzle.unit.packed_game` packs games, opens them again, and opens zips made
  otherwise, damaged, or naming files outside the folder.
