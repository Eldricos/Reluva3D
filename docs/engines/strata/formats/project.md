# Strata: a project's folder and `strata.ini` (`.ini`)

> **Status:** decoded · **Code:** `src/engines/strata/project.cpp` · **Checked on:** the demo and the empty project `reluva-tool strata new` makes · **Confidence:** from the code unless marked

## Overview

A game made with Strata is a folder, its *project*: a `strata.ini`
naming the game and its episodes, its maps, and whatever it brings of
its own to use in place of, or beside, what the engine makes. The
launcher's **Add Game** finds a project by its `strata.ini`. Packed into
one file to hand out, a project is played as it is in its folder
([pack.md](pack.md)).

| In the folder | What |
|---|---|
| `strata.ini` | The game's title and episodes (below) |
| `maps/` | The maps, one `.smap` file each ([smap.md](smap.md)), and a map's script, if it has one, beside it as a `.script` file ([script.md](script.md)) |
| `prefabs/` | The editor's prefabs: a few sectors each, in `.smap` files, to insert in maps ([smap.md](smap.md#prefabs)) |
| `textures/` | PNG, TGA or BMP pictures for walls, floors and ceilings, named by their file's name; `NAME_1`, `NAME_2` and on the frames of a moving one ([content.md](../systems/content.md#textures)) |
| `textures.ini` | Textures Strata paints, and how fast and what for a texture is ([content.md](../systems/content.md#texturesini)) |
| `sprites/` | Pictures in place of the built-in monsters', items' and weapons' frames, by the frame's name |
| `sounds/` | WAV, OGG, FLAC, MP3 or VOC sounds in place of the built-in ones, by the sound's name, and new ones for `things.ini` to name; `captions.txt` names their captions ([content.md](../systems/content.md#sounds)) |
| `demos/` | Demos the title plays when left alone, recorded in the game ([recordings.md](recordings.md)) |
| `music/` | MIDI files, tracker modules (MOD, S3M, XM, IT) and recordings a map can play |
| `things.ini` | Changes to the built-in things ([things.md](things.md)) |
| `icon.png` | The launcher's icon for the game |
| `readme.txt` | The document the launcher offers |

Only `strata.ini` and `maps/` are needed; every folder can be left out.

## Layout

### The `[game]` section

| Key | What |
|---|---|
| `title` | The game's name, shown by the launcher and the title screen; `Untitled` without one |
| `author`, `version`, `description` | Shown on the title screen; the launcher shows the version |
| `start` | The first map, for a game of one episode; without it, the first map by name |
| `floors` | The maps the travel special goes between, for a game of one episode (below) |

### Episodes

`[episode1]` to `[episode9]`, each with a `title` and a `start` map, are
the episodes **New Game** offers. Without any, the game is one episode,
titled as the game, from `start`. A game goes from map to map by each
map's `next` ([smap.md](smap.md#the-maps-details)), and an episode ends
at a map with none.

An episode's `floors`, its maps apart by spaces or commas, floor 1
first, are those its `travel` specials go between, each kept as the
player leaves it ([gameplay.md](../systems/gameplay.md#floors)). An
episode needs none; one with floors starts at its `start` all the same,
which is usually floor 1. A name no map could have is left out.

```ini
[episode2]
title=The Tower
start=tower1
floors=tower1 tower2 tower3 roof
```

```ini
[game]
title=Outpost Strata
author=The Reluva contributors
description=Strata's demo: an outpost overrun, to fight through and to change in the editor.
start=map01
```

## Behaviour

A file in `textures/`, `sprites/` or `sounds/` that can't be read is left
out, and the title screen says how many such warnings there were; the
editor's map info lists them.

An episode whose `start` isn't a map's name (letters, digits, `_` and
`-`, 1 to 32 of them) is left out. Writing `strata.ini` back keeps the
sections and keys Strata doesn't read, and refuses a `start` no map
could have, or a floor no map could have. A single episode titled as
the game is written as `[game]`'s `start` and `floors`; one with a title
of its own keeps its section.

## In Reluva

`Project::load` and `Project::save` (`src/engines/strata/project.cpp`)
read and write `strata.ini`; detection, Verify Game Files and the title
the launcher shows all start there (`src/engines/strata/strata.cpp`).
Verify Game Files fails where an episode's first map isn't there or any
map doesn't read; the editor's checks and `reluva-tool strata check`
count an episode's missing first map an error too
([editor.md](../systems/editor.md#checks)). The editor's **Project** panel changes the title,
author, version, description and episodes, and makes new maps.
`reluva-tool strata new` makes a project: the demo, or with `empty` one
room to start from, each with its `icon.png` and `readme.txt`; it
refuses a folder that already has a `strata.ini` or maps.

## Sources and checks

- **Where the facts come from:** Strata's own code; the layout is its
  own.
- **How it was checked:** the `strata.unit.detection` tests find the demo
  and an empty project, and fail Verify Game Files on a broken map and
  a missing first map; `strata.unit.maps` writes `strata.ini` back with
  keys of its own, and refuses a bad start and a second `new` in one
  folder ([TESTING.md](../TESTING.md#unit-tests)).
