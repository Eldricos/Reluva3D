# Commander Keen 2: The Earth Explodes: creatures

> **Status:** done · **Code:** `src/engines/keen/vorticons/episode2/episode_world.cpp`, `src/engines/keen/vorticons/world_creatures.cpp`, `world_shots.cpp` · **Checked against:** the original running, step by step · **Confidence:** confirmed unless marked

## Overview

What moves in episode 2's levels besides Keen: four kinds of Vorticon and their
guards, the scrubs that carry him, platforms, and the spark of each weapon.
Speeds and "by chance" are as on [episode 1's
page](../../../systems/vorticons-creatures.md).

## How it works

### Numbers in a level

Read at `0x3b03`, in the order that episode 1's are:

| Number | What | How many | Touches Keen |
|---|---|---|---|
| 1 | a Vorticon | 73 | kills him |
| 2 | a youth | 29 | stuns him |
| 3 | an elite | 33 | kills him |
| 4 | a scrub | 59 | carries him |
| 5 | a guard robot | 16 | kills him |
| 6 | a platform | 13 | carries him |
| 7 | a weapon's spark, in the levels with a city | 8 | nothing |
| 255 | Keen | one a level | |

Any other number there belongs to a
[switch](../../../systems/vorticons-tiles.md#switches) or is left from the
level editor *(inferred)*.

### Vorticon

As episode 1's, with three things changed: one shot kills it, it doesn't jump
in the [dark](../../../systems/vorticons-tiles.md#switches), and going over an
edge it's in the air as after a jump. It dies in two pictures, not six.

### Youth

One shot kills it (`0x3fcc`, `0x404c`). It runs at 250, turns at walls, and by
a chance three times as likely as the usual one jumps with up to 400 upwards.
Keen is [stunned](../../../systems/vorticons-keen.md#being-hurt) for 400 ticks,
going on as it did.

### Elite

Three shots of Keen's kill it (`0x40ce`). A guard's or an elite's go through
it. By chance, each twice as likely as the usual one and tried in this order,
it:

1. jumps, with up to 300 upwards, but not in the dark;
2. turns towards Keen: at 200 if it stands on the same ground as he does, else
   at 100, its usual speed;
3. stops and aims for 30 ticks, shoots at 350 the way it went, and goes on
   once over 50 have passed (`0x41c2`).

### Scrub

One shot kills it. It goes at 80 round whatever it's on, held to it by its
wheels: along the ground to the left, up a wall, along a ceiling to the right
and down again (`0x42c1`, `0x444d`, `0x43c9`, `0x4345`). At a wall it turns
onto that, and at an edge round it. With nothing to hold to it
falls until it's on the ground (`0x44d1`), and then goes left.

Keen can [ride on it](#riding).

### Guard robot

Shots don't hurt it, and a guard's or an elite's go through it. It goes from
wall to wall at 100 (`0x4539`), over edges too, as it never falls, and takes 50
ticks to turn. By chance it aims for 50 ticks, then
shoots every time more than 20 have passed, until 150 (`0x45b0`): with steps
of 6 ticks, four shots. They fly at 350 the way it went.

### Platform

It flies from wall to wall at 75 and waits there for 75 ticks (`0x467c`). It's
placed 4 pixels higher than its tile. It never sleeps.

### Riding

A scrub or a platform is as solid as a wall to Keen (`0x5e7e`): he stands on
it and goes along, is stopped under it, and is pushed from the side. The
pogo stick works on it.

### The spark

It stands in the middle of the city's weapon ([what happens to
that](weapons.md)).

## In Reluva

As above.

## Sources and checks

- **Where the facts come from:** episode 2's program, at the addresses given;
  the counts from its levels. Its
  [sprites](../../../formats/vorticons-graphics.md) have names: `GRUNT` for the
  Vorticon, `YOUTH`, `ELITE`, `SCRUB`, `GUARD`, `PLATFORM` and `SPARK`.
- **How it was checked:** 49 lists of keys, most of them made at random, and [a
  whole
  game](../TESTING.md#the-game-files-test-with-your-own-copy-of-the-game), went
  the same way at every step in the original and in Reluva.
