# Commander Keen: Keen in a level, episodes 4 and 5

> **Status:** done · **Code:** `src/engines/keen/galaxy/keen.cpp`, `movement.cpp` · **Checked against:** both episodes running, step by step · **Confidence:** confirmed unless marked

## Overview

Keen walks, jumps, rides his pogo stick, climbs poles, hangs from ledges and
shoots. This page has his rules, and what the tiles do to him, in the terms of
[how the games run](galaxy-steps.md): places are in 256ths of a tile, 16 to a
pixel, and a speed is for one tick.

Addresses are episode 4's, unless a table says otherwise; episode 5's program
has the same code elsewhere. How he swims is with [the water
level](../games/keen4/systems/creatures.md#the-well-of-wishes).

## How it works

What he does is a [state](galaxy-steps.md#states), and its think function reads
the controls:

| What he does | Episode 4 | Episode 5 |
|---|---|---|
| Stands | `0x0bb95` | `0x0af5d` |
| Reads his book | `0x0bc5c` | `0x0b021` |
| Looks up, looks down | `0x0bc9a`, `0x0bce2` | `0x0b05f`, `0x0b0a7` |
| Walks | `0x0be2c` | `0x0b1f1` |
| Is in the air | `0x0c35b` | `0x0b779` |
| Rides the pogo | `0x0c4f5` | `0x0b913` |
| Is on a pole, climbs, slides | `0x0c6d3`, `0x0c789`, `0x0c81c` | `0x0baf1`, `0x0bba7`, `0x0bc3a` |
| Hangs from a ledge | `0x0c8e0` | `0x0bcfe` |
| Dies | `0x0cbb9` | `0x0bfd7` |

### Standing and walking

- **Walking** he goes 24 a tick, 6 ticks to a picture. In the first step it's a
  quarter of that. On a slope 4 or 8 a tick are added downhill, or taken off
  uphill.
- **Nothing under him** has him fall, going on at 8 a tick.
- **Moving ground,** of kinds 0x29 and 0x31, carries him 8 a tick to the right
  or left.
- **Left alone** he waits 200 ticks and looks up, 300 more and shrugs, 700 more
  and sits down to read, which goes on until a direction, jump or pogo. Seen in
  front of tile kind 16, a moon, he does something else in place of the shrug,
  once.
- **Up** takes a pole, uses what's behind him, or looks up; after 30 ticks the
  view goes up as far as it can. **Down** takes a pole or looks down, and the
  view follows after 30 ticks too.
- **Jump while looking down** drops him through the ground, if its top is all
  that stops him.

### In the air

- **A jump** goes up at 40 for 18 ticks, or until the button's let go; then he
  [falls](galaxy-steps.md#clipping). From walking he keeps 16 along the ground,
  and from standing none.
- **Steering** adds 2 every other tick, up to 24. With nothing held his speed
  goes down by 1 every other tick.
- **Falling** adds 4 every other tick, up to 70; in an easy game 3.
- **A ceiling** ends the rise, with a bump. Under a pole's hole he's put in
  line with it and goes on up.
- **Landing** he walks on or stands, and a jump needs the button pressed anew.

### The pogo stick

- It goes up at 48 for 24 ticks, at once and at every landing. If jump isn't
  held he falls as he rises, until the last 9 ticks, which go as they do in a
  high one.
- Steering adds 1 every other tick, up to 24; he never slows by himself.
- The button gets him off; in the air it gets him on.

### Poles

- He takes one that's at his middle, going up or down, but not within 19 ticks
  of jumping off one. He's then in line with it and nothing stops him.
- **Climbing** is 8 a tick and **sliding** 24. At the end of it he falls; at
  ground that he slides to, he stands and looks down.
- **Jumping off** goes up at 20 for 10 ticks, and 8 a tick to a side that's
  held.
- He can shoot from it: ahead, up or down.

### Ledges

Falling, with a direction held, he takes hold of the corner of a tile that has
nothing over it, as his hands (64 above his box) pass its top (`0x0d448`). Up
or the way he faces climbs it in four pictures of 10 ticks; down or the other
way lets go.

### Shooting

- A shot goes 64 a tick, up, down or the way he faces. In the air, looking down
  goes down. With none left there's a click.
- **It bursts** on a tile's side, but goes on through a pole's hole.
- **Past the view** it still hits what's asleep, and wakes it, until it's 10
  tiles beyond the view's sides or 6 beyond its top and bottom (`0x0e65a`).

### What tiles do

The front layer's sixth list says what a tile is to him, in its lowest seven
bits (`0x0d0e9`; `0x0c3fc` in episode 5):

| Number | What |
|---|---|
| 1 | a pole |
| 2 | a door, two tiles wide, or in episode 5 a teleporter |
| 3 | kills |
| 4 | a drop of water: the hundredth gives a life |
| 5, 6 | a switch, for a platform's block |
| 7 to 10 | a holder for a gem, by its colour |
| 11 to 14 | on the map, [the water's edges](../games/keen4/systems/map.md#swimming) |
| 15 | a switch that builds a bridge, or takes it away |
| 16 | a moon |
| 21 to 28 | 100, 200, 500, 1,000, 2,000 or 5,000 points, a life, ammunition |
| 32 | in episode 5, a door that takes [the keycard](../games/keen5/systems/creatures.md#doors); in 4 as 2 |
| 57, as ground | in episode 5, [a fuse](../games/keen5/systems/creatures.md#fuses) |

- **Doors and switches** are used with up; he walks to the middle first. What
  they work on is in the [info layer](../formats/galaxy-levels.md), a byte
  across and one down. A door leads to that place, and the 110 ticks from his
  going in are safe.
- **A gem** goes into a holder that he walks over with it. The door, as many
  tiles down as are alike, opens a picture at a time.
- **Ammunition** is 8 shots in an easy game and 5 in others.
- **Ground of kinds 8 to 15** kills too, once he stands on it.
- **Points** give a life at 20,000, then each time at twice as many.

### Dying

Whatever kills him, nothing does within 30 ticks of the last time. He's thrown
up at 40 and 16 to the right, in one of two pictures by chance, falls as in an
easy game, and the level ends once he's out of view. Below the level's last
rows he dies too, and by its sides he leaves it as through its exit.

## In Reluva

As the originals. The states and their pictures are read from the player's
program; what the functions do is written here, each found by its address in
the state's line.

The original goes on looking at tiles in line with the box he had when one of
them has killed him, which changes it; so does Reluva (`touchTiles`).

## Sources and checks

- **Where the facts come from:** `KEEN4E.EXE` and `KEEN5E.EXE`, at the
  addresses given.
- **The demos** were played by the original and by Reluva: the same objects,
  tiles, progress and random numbers at each step. Demos 0 to 3 of episode 4
  have 812, 687, 749 and 645; the five of episode 5 have 842, 1,024, 1,381,
  1,267 and 703.
- **Keys made up by chance** were played in both, begun wherever a program
  found that Keen could stand: nine lists for each of episode 4's 17 levels,
  and 520 for episode 5's 13. Each was the same, step for step, but for ten in
  episode 5: in nine he went above the map's top row, where the original reads
  other memory, and in one he began inside a wall.
- **A whole game** of each from its start to its ending, 2,469 steps in episode
  4 and 3,085 in 5, was the same. It starts each level near its end, with the
  harness's `place`, so it isn't a playthrough.
- `keen.unit.episode4` has him walk, stop at a wall, jump and die in made-up
  levels, and `keen.unit.episode5` walk and be pushed.
