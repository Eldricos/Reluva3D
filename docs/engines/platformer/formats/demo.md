# Platformer: demos (`demos/*.txt`)

> **Status:** decoded · **Code:** `src/engines/platformer/formats/demo.cpp`, `src/engines/platformer/frontend/demo.cpp` · **Checked on:** the unit tests' and the engine test's demos · **Confidence:** Reluva's own

## Overview

A demo is a level played by a recording of a player's controls, a tick
at a time, shown on the title screen after a while there
([front-end.md](../systems/front-end.md#demos)). A game's demos are the
`.txt` files in its `demos/` folder, named as the game takes names
([lvl.md](lvl.md#overview)), played in turn by their names. The editor
records one with F9 while trying a level saved
([editor.md](../systems/editor.md#trying-a-level)); it can be written by
hand as well.

## Layout

The same text as levels' ([lvl.md](lvl.md#layout)): two sections.

### [demo]

| Key | What | If it isn't there |
|---|---|---|
| `level` | Its level's file in `levels/`, or in its episode's folder | Needed |
| `episode` | In a game of episodes, the episode it's of, by its id ([game-ini.md](game-ini.md#episodes)): the title plays it with that episode's settings and folder. Written only when there is one | The game's first episode |
| `skill` | The difficulty: 0 Easy, 1 Normal, 2 Hard | 1 |
| `start` | Where the player starts, `x,y` in the world's units (16 to a pixel, the player's feet), as the editor's Shift+F5 tries from the mouse | The level's start |

### [presses]

A line for each run of ticks with the same controls held:
`<ticks> <letters>`, the ticks 1 or more, the letters those held, `-`
for none:

| Letter | Held |
|---|---|
| `L`, `R`, `U`, `D` | Left, right, up, down |
| `J` | Jump |
| `P` | Pogo |
| `S` | Shoot |
| `W` | Next weapon, in a game with weapons ([objects.md](../systems/objects.md#weapons)) |
| `I` | Use item, in a game with items ([objects.md](../systems/objects.md#items-to-carry)) |
| `N` | Next item, likewise |

The editor records `W` only in a game with weapons and `I` and `N` only
in one with items, whatever was pressed, so that a demo of a game
without them is as one recorded before they were made, and a Reluva
from before reads it.

```ini
[demo]
level=meadow.lvl
skill=1

[presses]
40 R
12 RJ
30 R
20 -
```

The demo is the ticks in order, the first the level's first. A demo of
more than ten minutes (36000 ticks), a letter that isn't one of these, a
skill or a start that isn't one, or a file without its level, isn't one.
Other keys and sections are passed over.

## Behaviour

The level is made afresh, the player with game.ini's lives and shots,
and moved on a tick at a time by each tick's controls, as the editor's
try plays it: a life lost puts the player back at the last checkpoint
touched, and signs' messages aren't shown (in a trial the level waits
for one, so the ticks are the same). It ends with its last tick, or at
the level's exit. As the world is the same for the same controls
([physics.md](../systems/physics.md)), the demo plays the same each
time, as it was recorded, while the level and game.ini are as they were
then; changed since, it plays on as the new level has it.

A demo of an episode the game no longer has isn't played. The editor's
recorded demo, in a game of episodes, is named `<episode>-<level>.txt`,
so that two episodes' levels of one name don't write over each other's.

## In Reluva

`parseDemo`, `writeDemo` and `demoFiles` (`src/engines/platformer/formats/demo.cpp`);
`DemoPlay` (`src/engines/platformer/frontend/demo.cpp`) plays one, or,
with no presses, the engine's own player. The editor writes the runs
from the ticks it kept.

## Sources and checks

- **Where the facts come from:** the engine's own design. `W` was
  added with the weapon control, after the letters before it, so a demo
  recorded before has none and plays as it did; `I` and `N` with the
  item controls, the same way. A tick's presses are 16 bits in memory,
  as ten don't fit in 8 (`DemoTick`).
- **How it was checked:** `platformer.unit.demo` writes demos and reads
  them back the same, refuses damaged ones, plays one twice to the same
  world as ticking the level by hand, runs the engine's player through
  the sample's meadow, and records one in the editor and plays it back;
  `platformer.unit.episodes` writes and reads `episode`, and refuses one
  that isn't an id; `platformer.unit.health` writes and reads a `W`;
  `platformer.unit.items` an `I` and an `N`, and records none of the
  three in the editor for a game without weapons or items;
  `platformer.unit.sample` plays the sample game's own demo,
  `demos/meadow.txt`, to the meadow's exit;
  the engine test's `title demo` waits on the title for them.
