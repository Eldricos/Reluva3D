# Commander Keen 4: Secret of the Oracle: the map

> **Status:** done · **Code:** `src/engines/keen/galaxy/episode4/overworld.cpp`, `messages.cpp` · **Checked against:** the original running, step by step · **Confidence:** confirmed unless marked

## Overview

The Shadowlands, level 0, 61 by 66 tiles: Keen walks it from level to level,
opens ways by finishing them, swims once he has the wetsuit, and is carried
over the desert by the foot.

## How it works

It runs as [a level
does](../../../systems/galaxy-steps.md#the-order-of-a-step), with Keen's own
states for it (`0x0df9f`, `0x0dfe0`).

### Numbers

In the info layer:

| Number | What |
|---|---|
| 3 | where Keen starts |
| 33 | the mirage |
| 0xC001 to 0xC012 | the entrance of a level, 1 to 18 |
| 0xD001 to 0xD011 | a gate that a level opens |
| 0xF001 to 0xF011 | the post for a level's flag |

### Walking

Eight ways, at 24 a tick. Jump, pogo or both enter the level whose entrance
is among his tiles. Where he stood is kept in the progress.

### Levels that are done

When the map starts, their entrances' numbers are taken out, so they can't be
entered again, and so are their gates. Each has a flag on its post. The newest
flies there from Keen in 58 ticks.

### Swimming

Water's edges are tiles of kinds 11 to 14, by the way in: down, left, up and
right. Without the wetsuit he says that he can't, and is put back. With it he
swims on at 16 a tick, and gets out at an edge the other way.

The wetsuit lies in level 9, at the info number 35. Finding it ends that level.

### The mirage

Miragia, the way into level 9, is 6 by 4 tiles: there for 300 ticks, gone for
300, and in between it comes and goes by three pictures of 30 ticks. They're
kept in the map itself, at row 60. It doesn't come while Keen is in its place.

### The foot

Leaving a level by it flies Keen over the map, through everything: from the
west, places under 20 tiles across, to (30, 55) in 280 ticks; from elsewhere to
(16, 47) in 140.

## In Reluva

As the original.

## Sources and checks

- **Where the facts come from:** `KEEN4E.EXE`, at the addresses in the code's
  list, and the map's own numbers.
- **Checked:** keys made up by chance, 16 lists of them, were played in both:
  four of those swim with the wetsuit. 15 gave the same steps. In the other he
  began inside a wall, which pushed him above the map, where the original reads
  other memory. So did [a whole
  game](../../../systems/galaxy-keen.md#sources-and-checks), whose flags and
  gates come as in the original.
