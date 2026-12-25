# Commander Keen 5: The Armageddon Machine: the map

> **Status:** done · **Code:** `src/engines/keen/galaxy/episode5/overworld.cpp`, `messages.cpp` · **Checked against:** the original running, step by step · **Confidence:** confirmed unless marked

## Overview

The Omegamatic, level 0, 52 by 114 tiles: Keen goes up it from level to level,
rides its elevators, and may come upon a teleporter to the moon Korath III,
which is the map's lowest part, below row 100.

## How it works

It runs as [a level
does](../../../systems/galaxy-steps.md#the-order-of-a-step). Keen walks and
goes into levels as on [episode 4's map](../../keen4/systems/map.md#walking),
and gates and flags are its too, but that a flag is there at once.

### Numbers

In the info layer:

| Number | What |
|---|---|
| 3 | where Keen starts |
| 26 | where he comes out on the moon |
| 0xC001 to 0xC00D | the entrance of a level, 1 to 13 |
| 0xD002 to 0xD00D | a gate that a level opens |
| 0xF001 to 0xF00D | the post for a level's flag |
| 0x141E, 0x1638, 0x184D, 0x1A38, 0x181F | where the teleporter or the elevator there leads: across in the high byte, down in the low one |

### Elevators

Two, each with a door at either end. What front tiles do says which side of the
door Keen came to: 0x21 and 0x22; the teleporter is 0x14 (`0x0db95`).

1. Keen walks in, and the door shuts in 6 pictures, 8 of the monitor's each
   (`0x0d959`).
2. He rides unseen, at 64 up or down and 12 across, and the view follows
   (`0x0d719`).
3. The door opens the same way, and he walks a tile out.

| Doors | Open |
|---|---|
| (24, 76) and (22, 55) | the first shut and the second open when the map starts with him outside rows 75 to 100 |
| (26, 55) and (24, 30) | the first once levels 4, 6, 8 and 10 are done; the second when it starts with him above row 40 or on the moon |

### The teleporter

Level 11 has a second exit. Leaving by it puts Keen on the moon, where level 13
is. The teleporter there brings him back to the map's top, at (20, 30),
whichever way he had come (`0x0d400`).

## In Reluva

As the original.

## Sources and checks

- **Where the facts come from:** `KEEN5E.EXE`, at the addresses given, and the
  map's own numbers.
- **Checked:** 24 lists of keys made up by chance, one that rides both
  elevators both ways and takes the teleporter, and a whole game, played in
  both, gave the same steps.
