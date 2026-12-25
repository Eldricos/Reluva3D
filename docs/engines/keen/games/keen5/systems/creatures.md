# Commander Keen 5: The Armageddon Machine: creatures

> **Status:** done · **Code:** `src/engines/keen/galaxy/episode5/episode.cpp`, `walkers.cpp`, `shikadi.cpp`, `machines.cpp`, `fliers.cpp`, `things.cpp`, `src/engines/keen/galaxy/creatures.cpp` · **Checked against:** the original running, step by step · **Confidence:** confirmed unless marked

## Overview

What moves in episode 5's levels besides Keen: creatures, platforms, guns; and
the fuses that he's there to break. They're run as [any
object](../../../systems/galaxy-steps.md#objects) is. Speeds are in 256ths of a
tile for each tick, so 16 is a pixel, and there are 70 ticks to a second.

## How it works

### Numbers in a level

The [info layer](../../../formats/galaxy-levels.md) says what starts where.
Those in three numbers are always there, there from a normal game on, and there
in a hard one alone.

| Number | What | Shot | Touches Keen |
|---|---|---|---|
| 1, 2 | Keen, facing right or left | | |
| 3, 26 | Keen on [the map](map.md#numbers) | | |
| 4 to 6 | a Sparky | stuns | kills |
| 7 to 9 | a Shikadi Mine | nothing | its pieces kill |
| 10 to 12, 22 to 24 | a Slicestar that goes up and down, or to and fro | 20 burst it | kills |
| 13 to 15 | a Robo Red | makes it shoot | kills |
| 16 to 18 | a Spirogrip | nothing | kills |
| 19 to 21 | a Slicestar that bounces | 50 burst it | kills |
| 25 | the view doesn't go past this row | | |
| 27 to 30 | a platform that starts up, right, down or left | | carries him |
| 31 | where platforms turn back | | |
| 32 | a platform that sinks | | carries him |
| 33, 34, 35 | one that stays: in an easy game, up to a normal one, always | | carries him |
| 36 to 39 | a platform on a track | | carries him |
| 40 | a platform that flees | | carries him |
| 41 | [a fuse](#fuses) | | is broken with the pogo stick |
| 42 to 44 | a Little Ampton | stuns | pushes him; on a pole it kills |
| 45 to 48, 49 to 52, 53 to 56 | a gun: up, right, down or left; the second four from a normal game on, the third in a hard one | | its shots kill |
| 57 to 68 | an item, as [episode 4's](../../keen4/systems/creatures.md#numbers-in-a-level) | | is taken |
| 69 | ammunition, if he comes with fewer than 5 shots | | |
| 70 | the keycard | | is taken |
| 71 to 73 | a Volte-Face | stops it for 300 ticks | kills |
| 74 to 76 | a Shelley | breaks it | breaks on him |
| 77 to 79 | a Spindred | nothing | kills |
| 80 to 83, 84 to 87 | a small platform on a track; one that goes to and fro | | carries him |
| 88 to 90 | a Shikadi Master | makes it throw | kills |
| 91 to 98 | a track's way from there: up, right, down, left, then up right, down right, down left, up left | | |
| 99 to 101 | a Shikadi | the fourth stuns | kills, as its spark does |
| 102 to 104 | a Shockshund | the second stuns | kills, as its bark does |
| 105 to 107 | a Sphereful | nothing | kills |
| 124 | one of the people of Korath | stuns | pushes him |

- **Stunned** creatures lie with stars above them, as in episode 4, and stay
  so. A shot throws them up a little first.
- **One that takes more than one shot** is drawn white twice after each.
- **By chance** is a [random
  number](../../../systems/galaxy-steps.md#random-numbers) from 0 to 255 under
  the one given.
- **Pushing** moves Keen as far as the other's side came into him in that step
  (`0x09d82`).

### Sparky

Goes 128 every 8 ticks. As often, by a chance of 64, it stops and looks both
ways. If Keen is there, within a tile above or below, it runs on the spot for
three turns, then charges at 128 every 4 ticks until a wall or an edge.

### Little Ampton

Goes as fast as Sparky. At a computer it works for 60 ticks. At a pole, by a
chance of 196, it goes up or down it at 32, and gets off at a floor, by half a
chance if the pole goes on and always where it ends. On the pole it kills what
it touches.

### Shelley

Goes 128 every 8 ticks to an edge and looks down for 100. If Keen comes below
it, 1 to 3 tiles ahead, it jumps at 16 along and 24 up. It breaks where it
lands, on Keen, or when shot.

### Shikadi

Goes 128 every 8 ticks, and by a chance of 16 stands for 32. It follows Keen
when he's on a pole, or within a tile of its height. A pole that it comes to in
his column it touches, which sends a spark along at 48 a tick, up or down to
where he is. With Keen elsewhere it does so to any pole in view.

### Shikadi Master

Stands. By a chance of 64 every 32 ticks it throws a spark towards Keen, and
the next time vanishes. The spark flies at 48, and on the ground becomes two
that run apart until a wall. Vanishing leaves two such too. It tries nine
places by chance, up to 16 tiles from Keen, for one with room around it, and
falls from there; with none it's back where it was.

### Shockshund

Runs at Keen, 128 every 8 ticks. As often, by a chance of 16, it sits for 80
ticks, and by one of 128 barks: the bark flies at 60. With Keen higher or
lower, or past an edge, it jumps at 40 along and up.

### Shikadi Mine

- **It goes** from tile to tile at 10, through anywhere 3 tiles by 2 fit:
  towards Keen, along the way in which he's nearer first, and back only if
  there's no other. To turn, its eye goes to its middle and out to the new
  side, 4 a tick.
- **It bursts** when he's near: from 2 tiles left of its place to 5 right, 3
  above to a third of a tile below. Six pieces fly, and they kill.

### Robo Red

Goes 64 every 6 ticks. When it sees Keen level with it, by a chance of 16, or
is shot at, it stops for 40 ticks and shoots ten times, every 10 ticks. The
shots go at 60, up and down by 8 in turn, and each throws it back by 64.

### Volte-Face

Follows its track at 32, for ever.

### Slicestar

One sort goes to and fro as [a platform](#platforms-and-guns) does; the other
at 24 aslant, and turns at what it meets.

### Spirogrip

Holds on for 150 ticks, lets go, and turns: an eighth of a turn every 8 ticks.
As it points up, right, down or left it flies off that way by a chance of 21,
at 48, until it holds on again.

### Spindred

Bounces between the floor and the ceiling: falls by 3 every other tick, up to
70, and goes up again at 40. At every third time it goes at 68 and falls the
other way.

### Sphereful

Floats, and falls a little: 1 is added to its speed every 16 ticks, up to 8,
down and towards Keen. It bounces off the ground at 4 to 12, more with him
above it. Four sparks go round it every 128 ticks.

### Platforms and guns

- **A platform** goes at 12, and turns back where the info layer has a 31. The
  small ones do the same.
- **On a track** it goes at 12 from tile to tile, each of which has the next
  way.
- **One that flees** waits until Keen jumps facing it, within 4 tiles of its
  side and 6 above or below. It goes away from him, at 32 for 48 ticks, and
  comes back at 16.
- **A gun** shoots every 120 ticks, and its shots go at 64.

### Fuses

| Level | Fuses |
|---|---|
| 4, Energy Flow Systems | 2 |
| 6, Regulation Control Center | 3 |
| 8, Neutrino Burst Injector | 1 |
| 10, Brownian Motion Inducer | 4 |
| 12, Quantum Explosion Dynamo | the machine |
| 13, Korath III Base | 1 |

- **Keen breaks one** by landing on it on the pogo stick, falling at 48 or
  faster. Slower, or on his feet, it only sounds.
- **With the last one broken** the level ends 60 ticks later.
- **The machine** of level 12 is behind a wall that only a mine's pieces reach.
  When one touches it, the game is won.

### Doors

- **The wide one,** by which most levels end, needs the keycard, which it
  keeps. It opens in four pictures, 15 ticks each.
- **A teleporter** is a common door drawn otherwise, and flashes.

## In Reluva

As the original. Each creature's functions are found by their addresses in its
states' lines, and those lines are read from the player's program, as is the
table of how [something thrown](../../../systems/galaxy-keen.md) bounces.

- **A track that ends** stops what's on it; the original gives up with an
  error. None ends in the game's levels.

## Sources and checks

- **Where the facts come from:** `KEEN5E.EXE`. The functions are at the
  addresses beside each in the code's lists. The names are KeenWiki's
  *(published)*.
- **Checked:** the game's five demos, over 500 lists of keys made up by chance
  in its thirteen levels, and a whole game, [the same step for
  step](../../../systems/galaxy-keen.md#sources-and-checks).
- `keen.unit.episode5` has pushing and fuses in made-up levels.
