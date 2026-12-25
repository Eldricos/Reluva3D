# Commander Keen 3: Keen Must Die!: the map

> **Status:** done · **Code:** `src/engines/keen/vorticons/episode3/episode_map.cpp` · **Checked against:** the original running, step by step · **Confidence:** confirmed unless marked

## Overview

What the map of the Vorticons' planet (`LEVEL80.CK3`, 70 by 73 tiles) has
beyond [every episode's](../../../systems/vorticons-map.md): a sea monster that
carries Keen, 16 teleporters, and what he thinks at his ship.

## How it works

### Numbers

| Number | What |
|---|---|
| 1 to 16, with bit 15 or not | a level's entrance, as in episode 1 |
| 0x14 | the ship |
| 0xf00, plus 16 times which one it is, plus where it goes | a teleporter |
| 0x2000 | the sea monster's way |
| 0x2100 | the same, where it waits |
| 0x2200 | where it sets Keen down |

### The sea monster

- **It starts** where its way crosses the map's middle column, going left
  (`0x891b`), and goes on through every step, seen or not (`0x8e1d`).
- **Its way** is a loop. It moves an eighth of a tile a step; at each tile it
  goes to the next one round it that's on the way and isn't the one it came
  from. At a waiting tile it stays for 122 steps.
- **It takes Keen along** once his place is inside its picture (`0xb754`). The
  view follows it, and he can't walk.
- **He gets off** by a direction held towards a landing tile next to it. It
  doesn't take him again for 30 steps.

Levels 13 and 16 are only reached so.

### The teleporters

Each leads to one other, which may lead elsewhere (`0xb84f`). At both ends it
flickers through 4 pictures twice, 4 of the monitor's pictures to each. The
view then has Keen 10 tiles from its left and 6 from its top, unless the map
ends before that.

### The ship

It shows one of four things that Keen thinks, by a draw from the [adding random
numbers](../../../systems/vorticons-steps.md#random-numbers).

### The game's course

Level 16 done leads to [the ending](mortimer.md#the-ending). With no Keen
left, the game just ends.

## In Reluva

As above.

## Sources and checks

- **Where the facts come from:** episode 3's program, at the addresses given,
  and its map.
- **How it was checked:** [the whole
  game](../TESTING.md#the-game-files-test-with-your-own-copy-of-the-game) has
  the monster's rides and teleporters in it, and a short list the ship; both
  went the same way at every step in the original and in Reluva. Each was
  compared as pictures too, in DOSBox.
