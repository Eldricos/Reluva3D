# Platformer: the game's settings (`game.ini`)

> **Status:** decoded · **Code:** `src/engines/platformer/formats/project.cpp` · **Checked on:** the sample game, and the unit tests' · **Confidence:** Reluva's own

## Overview

`game.ini`, at the top of a game's folder, is what makes the folder a
game of this engine's: the launcher finds a game by it, in any case of
its name, and lists it by its title. The rest of the game is beside it:
`levels/`, and where it has them, `music/`, `sounds/`, `tiles.png`,
`sprites.png`, `story.txt`, `ending.txt`, `readme.txt`, `title.png` and
`icon.png`.

## Layout

The same text as levels' ([lvl.md](lvl.md#layout)). A file whose `[game]`
has no `engine=platformer` isn't one of this engine's. Keys of `[game]`
and `[player]` other than those below, and other sections, whatever
lines they hold, are kept, unused: the editor writes them back as they
were, the keys after those it knows and the sections at the end.
Comments and blank lines are not kept: a game.ini the editor saves has
no comment but its own first line.

### [game]

| Key | Value | If it isn't there |
|---|---|---|
| `engine` | `platformer` | Needed |
| `title` | The game's name | Untitled Game |
| `author` | Who made it, shown on the title screen | None |
| `start` | The level or map a new game begins in, in `levels/` (not empty) | `world.lvl` |
| `lives` | At the start of a game, 0 to 99 (0 plays as 1) | 3 |
| `extra_life` | A life each time the score passes a multiple of this, up to 100000000; 0 for none | 20000 |
| `drops_for_life` | A life for collecting this many drops, up to 10000; 0 for none | 100 |
| `ammo` | Shots at the start, 0 to 99 | 5 |
| `goal_count` | Goal items that win the game, up to 1000: a level left by its exit with all of them collected wins it; 0: the levels win it | 0 |
| `goal_name` | What the goal items are called in the status window | goal items |
| `title_music`, `map_music` | `.mid` files in `music/` for the title screen and the world map | None |
| `editor` | `0` keeps the Level Editor out of the main menu | `1` |

`start`, `title_music` and `map_music` are file names as the game takes
them ([lvl.md](lvl.md#overview)). A value out of its range, a file named
otherwise, or a line that isn't `key=value` refuses the file, with its
line.

### [player]

The player's numbers ([physics.md](../systems/physics.md#the-numbers)),
in units (a sixteenth of a pixel) and ticks (a sixtieth of a second):

| Key | What | Default | Range |
|---|---|---|---|
| `walk` | Speed walking, a tick | 24 | 1-256 |
| `air` | How quickly the speed changes in the air | 2 | 1-256 |
| `jump` | Speed up, jumping | 56 | 1-512 |
| `jump_hold` | The longest a held jump keeps that speed, in ticks | 10 | 0-120 |
| `coyote` | Ticks after walking off an edge in which jump still jumps; 0 for none | 6 | 0-60 |
| `jump_buffer` | Ticks before landing in which a jump pressed in the air jumps on landing; 0 for none | 6 | 0-60 |
| `gravity` | Added to the speed down each tick | 4 | 1-64 |
| `max_fall` | The fastest fall | 72 | 1-256 |
| `pogo` | A bounce on the pogo stick | 52 | 1-512 |
| `pogo_high` | A bounce with jump held | 62 | 1-512 |
| `pogo_hold` | The longest a high bounce keeps its speed, in ticks | 14 | 0-120 |
| `climb` | Up a pole | 16 | 1-256 |
| `slide` | Down a pole | 40 | 1-256 |
| `shot` | A shot's speed | 80 | 1-512 |
| `shot_ticks` | The longest a shot flies | 90 | 1-600 |

A value out of its range, or not a number, refuses the file, with its line.
The editor writes only those whose value isn't the default, and no
`[player]` when none is.

## In Reluva

`parseProject` and `writeProject` (`src/engines/platformer/formats/project.cpp`).
The launcher's detection and Verify Game Files read it
(`src/engines/platformer/platformer.cpp`); Verify Game Files also reads
`start`'s level. The editor's Game panel sets every key
([editor.md](../systems/editor.md#the-panels)).

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** `platformer.unit.formats` writes it and reads
  it back the same, and refuses values out of range;
  `platformer.unit.detection` finds games by it.
