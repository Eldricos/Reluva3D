# Commander Keen 4: Secret of the Oracle: creatures

> **Status:** done · **Code:** `src/engines/keen/galaxy/episode4/episode.cpp`, `walkers.cpp`, `jumpers.cpp`, `fliers.cpp`, `swimmers.cpp`, `things.cpp`, `src/engines/keen/galaxy/creatures.cpp` · **Checked against:** the original running, step by step · **Confidence:** confirmed unless marked

## Overview

What moves in episode 4's levels besides Keen: creatures, council members,
platforms, mines and guns; and the level under water. They're run as [any
object](../../../systems/galaxy-steps.md#objects) is. Speeds are in 256ths of a
tile for each tick, so 16 is a pixel, and there are 70 ticks to a second.

## How it works

### Numbers in a level

The [info layer](../../../formats/galaxy-levels.md) says what starts where.
Some come in up to three numbers: always there, from a normal game on, and in a
hard one alone.

| Number | What | Shot | Touches Keen |
|---|---|---|---|
| 1, 2 | Keen, facing right or left | | |
| 3 | Keen on [the map](map.md) | | |
| 4 | a council member | goes by | is rescued |
| 5, 49, 50 | a berkeloid | bursts | kills |
| 6 | the princess | goes by | gives a hint |
| 7, 51, 52 | a wormouth | stuns | kills when it bites |
| 8, 45, 46 | a skypest | bursts, blows it along | kills |
| 9 | a thundercloud | goes by | wakes; its lightning kills |
| 10 | the foot | goes by | takes him across the map |
| 11 | an inchworm | goes by | nothing |
| 12 | a bounder | stuns | carries him |
| 13 | an egg | breaks it | breaks |
| 14, 47, 48 | a lick | stuns | kills when it spits |
| 15, 87, 88 | a dopefish | | eats him |
| 16 | a schoolfish | | nothing |
| 17, 23, 24 | a blue sprite | goes by | nothing; its shot kills |
| 18 | a treasure eater | stuns | nothing |
| 19 | a mimrock | stuns | kills when it jumps |
| 20, 73, 74 | an arachnut | stuns for a while | kills |
| 21 | a mad mushroom | bursts | kills |
| 22, 43, 44 | a poison slug | stuns | kills, as its slime does |
| 25, 26 | the view doesn't go past this row, or column | | |
| 27 to 30 | a platform that starts up, right, down or left | | carries him |
| 31 | where platforms turn back | | |
| 32 | a platform that sinks | | carries him |
| 33 | [the mirage](map.md#the-mirage), on the map | | |
| 34 | ammunition, if he comes with fewer than 5 shots | | |
| 35 | the wetsuit | | is found |
| 42 | Keen under water | | |
| 53 to 56, 79 to 82, 83 to 86 | a dart gun: up, right, down or left | | its darts kill |
| 57 to 68 | an item: four gems, 100 to 5,000 points, a life, ammunition | | is taken |
| 69 to 72 | a mine, as platforms start | | kills |
| 76, 77, 78 | an eagle | stuns for a while | kills |

- **Stunned** creatures lie with stars above them: three pictures, 10 ticks
  each.
- **By chance** is a [random
  number](../../../systems/galaxy-steps.md#random-numbers) from 0 to 255 under
  the one given.

### Poison slug

Goes 64 at a time, every 8 ticks. As often, by a chance of 16, it turns to
Keen, stops for 60 ticks and leaves slime, which is there for 360.

### Arachnut

Goes 128 every 6 ticks. Shot, it lies for 320 ticks, and gets up towards Keen.

### Wormouth

Creeps at 16. With Keen more than 3 tiles away it stops, by a chance of 6, and
looks round both ways, then goes the way it saw him. It bites one a tile above
or below at most and up to 1.5 tiles ahead on the right, 2 on the left; one
behind it isn't hurt.

### Berkeloid

Floats at 8, up and down by a tile. By a chance of 32 at each picture it turns
to Keen; by one of 8, or of 65 with Keen ahead and no more than a tile above or
below, it throws a fire. That goes 48 ahead and 8 up, falls, and burns where it
lands.

### Mad mushroom

Jumps on the spot at 40 upwards, and every third time at 68. It falls by 3.

### Bounder

Jumps at 50 upwards: twice or more on the spot, then left or right at 24 or
neither, by chance. With Keen on it, it goes the way he leans: with
his box a quarter of a tile beyond its own.

### Lick

Jumps towards Keen: at 32 both along and up if he's more than 3 tiles away, at
16 nearer. With him a tile above or below at most, and up to 1.5 tiles ahead on
the right or 2 on the left, it spits fire for 32 ticks.

### Eagle and egg

The egg breaks when it's touched or shot, into three pieces of shell and an
eagle that stands for 120 ticks. It walks towards Keen at 128 every 7
ticks. When he stands on ground 3 tiles above it or higher it takes off,
and flies to him at up to 16 each way, until it's level with him on ground.
Shot, it lies for 320 ticks.

### Skypest

Flies about at up to 20 each way and turns by chance. Where it lands it cleans
itself for 400 ticks. Then alone it can be stopped: by the pogo stick on
top of it.

### Thundercloud

Asleep until Keen touches it. Then it goes after him at up to 10, and when
he's under it, within 4 tiles, it stops, flashes and strikes a tile below
itself.

### Blue sprite

Floats up and down on its place, nothing in its way. When Keen comes level with
it, it turns to him; if he's still there 40 ticks later it shoots, at 64.

### Treasure eater

Stands for 40 ticks at most, then jumps straight up at a drop or an item within
three tiles above, or 20 ahead if there's somewhere to land 4 tiles on, or
turns. When it has turned twice it vanishes, and comes back at the next item
that lies about; with none left it's gone.

### Mimrock

A stone, until Keen is within 5 tiles above or below, more than 3 away, and
looks the other way. It walks after him then, stops when he looks round, and
jumps from 4 tiles away.

### Inchworms and the foot

An inchworm creeps towards Keen, 128 every 30 ticks. When one touches eleven
others in one step, all twelve are gone and the foot stands there. Touching it
ends the level and [takes Keen across the map](map.md#the-foot).

### Council members and the princess

- **A council member** walks about and stops to think for 120 ticks at a time.
  Eight are to be rescued. On level 14 the janitor stands there instead: he
  has his say, and the level goes on.
- **The princess** floats up and down on levels 5 and 7, and has another hint
  in each.

### Platforms, mines and guns

- **A platform** goes at 12 and turns back where the info layer has a 31.
  Between two of them it stays: that's how
  [a switch](../../../systems/galaxy-keen.md#what-tiles-do) stops one.
- **A sinking one** goes down half a tile under Keen, then falls to the next
  31. It rises again when he's off it.
- **A mine** goes as a platform does.
- **A dart gun** shoots every 150 ticks. The dart goes at 64.
- **A missile** of any kind is gone at the first tile that stops it.

### The Well of Wishes

Level 17 is under water, and Keen swims (`0x0f707`):

- **Jump** is a stroke: 18 a tick each way that's held.
- **Every eighth tick** the water takes 1 from his speed, or 3 when it's over
  12; a direction held adds 2. He sinks at 4.
- **Every 60 ticks** he lets out a bubble.
- **A schoolfish** follows him at up to 10 and does nothing.
- **The dopefish** follows him so too, and eats him or any schoolfish it
  touches: it takes it at 32, goes back to where it was, and burps.

## In Reluva

As the original. Each creature's functions are found by their addresses in its
states' lines, and those lines are read from the player's program.

- **Its slips are kept:** the treasure eater looks at the wrong tiles after one
  that it has eaten in a row (`0x11d0a`), and leaves the next.

## Sources and checks

- **Where the facts come from:** `KEEN4E.EXE`. The functions are at the
  addresses beside each in the code's lists. The names are the game's own, and
  KeenWiki's *(published)*.
- **Checked** as [Keen is](../../../systems/galaxy-keen.md#sources-and-checks):
  the demos, nine lists of keys made up by chance in each level, and a whole
  game, the same step for step.
- `keen.unit.episode4` has some of them in made-up levels.
