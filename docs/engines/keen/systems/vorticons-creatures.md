# Commander Keen: episode 1's creatures

> **Status:** done · **Code:** `src/engines/keen/vorticons/episode1/episode_world.cpp`, `src/engines/keen/vorticons/world_creatures.cpp`, `world_shots.cpp` · **Checked against:** the original running, step by step · **Confidence:** confirmed unless marked

## Overview

What moves in episode 1's levels besides Keen: five creatures, cannons that
shoot ice, and the chain over the last Vorticon. Where they start is in the
level's [plane of objects](../formats/vorticons-levels.md). Episodes
[2](../games/keen2/systems/creatures.md) and
[3](../games/keen3/systems/creatures.md) have their own. Speeds are in 4,096ths
of a tile for each tick, as on [the page on steps](vorticons-steps.md).

"By chance" below is a draw from the [table of random
numbers](vorticons-steps.md#random-numbers), 0 to 255, that comes out under
the step's ticks: 6 in 256 for a step of 6, about once in 1.8 seconds.

## How it works

### Numbers in a level

Read at `0x15eb`, from the top row down, each from the left:

| Number | What | Touches Keen |
|---|---|---|
| 1 | a Yorp | pushes him |
| 2 | a Garg | kills him |
| 3 | a Vorticon | kills him |
| 4 | a butler robot | pushes him |
| 5 | a tank robot | pushes him |
| 6 to 9 | an ice cannon: up and right, up, down, up and left | its ice freezes him |
| 10 | the chain | nothing |
| 255 | Keen | |

As they're placed, some of them look for Keen. He is wherever he was on the
map until his own number is reached, so what's placed before that may set off
the wrong way.

### Yorp

One shot kills it.

- **Walks** at 60, and turns at walls. On the ground, by chance, it hops with
  up to 128 upwards; or, by another chance, stops to look.
- **Looks** about for 200 ticks, then walks towards Keen.
- **Stunned** for 800 ticks when Keen lands on it, then looks. One that has
  been away from the view is awake at once when it comes back.

### Garg

One shot kills it.

- **Looks** for 80 ticks, which it starts with. Then it goes towards Keen: at
  60, or at 220 if it stands exactly as high as he does.
- **Walks**, turning at walls, at 60 again. By chance, unless it runs, it stops
  to look.
- **Running** over an edge, it leaps once, with 200 upwards.

### Vorticon

Four shots kill it, and 105 the commander, which is any in level 16.

- **Walks** at 90. By a chance twice as likely, it jumps with up to 300
  upwards; or, by another, changes between 90 and 120. It turns at walls.
- **Landing,** it looks for 80 ticks, then goes towards Keen.

### Butler robot

Shots don't hurt it. It rolls at 90, at first away from Keen. At a wall or
over an edge it stops and turns for 50 ticks; from an edge it first goes back
twice as far as it went.

### Tank robot

Shots don't hurt it. It falls until it stands, then rolls at 90, at first away
from Keen, and turns as the butler does.

By chance it stops and aims for 80 ticks, shoots the way it went at 350, waits
until 120, and turns towards Keen. Its shot kills any creature a shot kills,
and Keen; it bursts on a wall.

### Ice cannons

One no further than 3 tiles left of or above the view, 23 right of its first
tile and 13 below it shoots every 128 ticks, 0.88 seconds, all of them at
once (`0x204a`). The ice flies at 200 along each way it goes until it meets
a wall, and breaks into four bits. They fly apart at 300 both ways, through
walls, for 60 ticks, and do nothing (`0x2151`).

### The chain

A shot breaks it (`0x22bb`). The stone it holds, 9 tiles wide and 2 high, then
comes down 4 tiles, one each 32 ticks. The last Vorticon in
the list dies as the chain breaks, wherever it stands.

### Dying

What's shot is thrown up at 80 (but a Vorticon isn't), falls with no speed
along the ground, and goes through its pictures, 40 ticks each: 2 for a Yorp or
a Garg, 6 for a Vorticon. The last stays where it lies.

A Vorticon's death also has the screen's border run through colours for 300
ticks.

## In Reluva

As above, but the border keeps its colour
([differences](../games/keen1/KNOWN_DIFFERENCES.md)).

## Sources and checks

- **Where the facts come from:** episode 1's program, at the addresses given.
  Its [sprites](../formats/vorticons-graphics.md) have names: Yorp, Garg, `VORT`,
  `CAN` and `TANK`. What fans call the last two is used here
  ([KeenWiki](https://keenwiki.shikadi.net/wiki/Butler_Robot), *published*).
- **How it was checked:** in the runs named on
  [Keen's page](vorticons-keen.md#sources-and-checks). Each creature is awake in
  28 of them or more, a tank's shot in 12, the chain in 10 and ice in 4.
