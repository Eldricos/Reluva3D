# Commander Keen: tiles that do something, episodes 1 to 3

> **Status:** done · **Code:** `src/engines/keen/vorticons/world_tiles.cpp` · **Checked against:** the original running, step by step · **Confidence:** confirmed unless marked

## Overview

At the end of each step the game looks at every tile that Keen's box is over,
and does what the tile's
[behaviour](../formats/vorticons-program.md#the-tiles-table) says (`0x42ea`):
this is how he takes things, opens doors and dies on spikes. Addresses are
episode 1's; the same is at `0x712c` in episode 2 and `0x7993` in 3.

## How it works

### Behaviours

Where no episode is named, it's in all three.

| Number | What touching it does |
|---|---|
| −1, −2 | nothing: it's [drawn over sprites](vorticons-screen.md#in-front) |
| 0 | nothing |
| 1 | kills Keen |
| 2 to 5 | a door, opened by the key of the same place in 18 to 21 |
| 6 to 10 | gives 500, 100, 200, 1,000 or 5,000 points |
| 11 to 14 | a part of the ship: 10,000 points (episode 1) |
| 15 | the raygun: 5 shots |
| 16 | the pogo stick (episodes 1 and 2; no level of 2 has it) |
| 17 | the exit, once he stands or walks |
| 18 to 21 | a key |
| 22 | a statue, which says something (episodes 1 and 2) |
| 23, 25, 26 | a switch, for the pogo button |
| 24 | a teleporter: the level ends on the far side of the map (episode 1; 2 has the tiles, but no level has them) |
| 27 | [an ankh](vorticons-keen.md#being-hurt) (episode 3) |
| 28 | one shot (episode 3) |

In episode 1 no tile has −2, 25 or 26, and only the light switch has 23.

What's taken leaves a tile behind:

- **In episode 1** 0x8f, or 0x114 where points were in a tile from 0x131 on,
  which are the ones in secret places.
- **In episode 2** the same, and 0x114 where a raygun was from there on too.
- **In episode 3** the first of its row, 13 tiles to one: each row is a kind of
  ground, and what can lie on it.

Every 20,000 points give another Keen, but one gain never gives two.

### Doors

Without its key a door sets Keen back to the edge of a tile. With it, the key
is gone, both the door's tiles are emptied at once, and what's seen is the two
sliding down 32 pixels, one each 5 ticks, behind the two tiles under them
(`0x273d`).

### Switches

In front of one, the pogo button works it instead of the stick (`0x35d2`):

1. If the tile 3 to the right and 5 down is 0x1df, it's the one that shakes
   the earth: the view jumps about for 79 steps by up to 32 pixels, a message
   comes, and the level ends. It isn't counted as done. In episode 2 it's
   [the weapon's](../games/keen2/systems/weapons.md#the-button).
2. Tile 0x10f is a light switch: it changes between [the usual colours and
   dark ones](vorticons-screen.md#light).
3. Otherwise it's a bridge's. The tile changes between 0x1e0 and 0x1ed, and
   the switch's object number says where the bridge starts from there: tiles
   across in its low byte, down in its high one, each from −128 to 127.

A bridge grows by a tile each 12 ticks, of tile 0x10e, over tiles like the one
it started at: to the right, or to the left if the tile right of the start
stops Keen from the left. The switch again has it go back in the same way.

| Episode 2's switches | Levels |
|---|---|
| Lights | 4, 13, 15 and, four of them, 16 |
| Bridges | 5, 13 and, two of them, 16 |
| A weapon's button | the eight with a city |

No level of episodes 1 and 3 has one. In episode 1 the one that shakes the
earth stands in the title's level, where nobody plays.

### Statues

Seven levels of episode 1 have one, 2, 6, 9, 10, 11, 12 and 15, and two of
episode 2, 8 and 10. Touched, it opens a window with what it says and waits for
Enter, with the clock stopped (`0x24f4`). It then turns into tile 0x13b, or
0x1b2 in level 11, and is silent; in episode 2 it's gone. Tiles 0x177 and 0x178
there are marked as statues too, but they're solid, so Keen never touches one.

### The exit

Keen walks right at 60 until he's two tiles past the one he touched, and four
tiles are drawn over him: he goes out of sight through the door (`0x40ef`).

## In Reluva

As above. A tile, a door's place or a bridge outside the level does nothing,
where the original would read or write other memory.

## Sources and checks

- **Where the facts come from:** episode 1's program, at the addresses given,
  and the same functions in 2's and 3's.
- **How it was checked:** in the runs named on [Keen's
  page](vorticons-keen.md#sources-and-checks): everything that the levels have.
  A light switch and a bridge in episode 1, in a copy of level 1 and of the
  tiles' table changed to have them, played in both. A statue's window was
  compared as a picture, as was the earth's explosion in episode 2. What no
  level has is *(from the code)*.
- **What's in the levels** was counted in their files.
