# Commander Keen: the map, episodes 1 to 3

> **Status:** done · **Code:** `src/engines/keen/vorticons/overworld.cpp`, `game_over.cpp`, `src/engines/keen/vorticons/episode1/episode_map.cpp` · **Checked against:** the original running, step by step · **Confidence:** confirmed unless marked

## Overview

Between levels Keen walks on a map (`LEVEL80`) and chooses which to go into.
It's also where the game is saved. The game's course, from the map to a level
and back, is one function (`0x7c04`; episode 2's is `0x8014`).

This page is what all three have, and what episode 1's has beyond that: his
ship, which waits for its missing parts, and teleporters. Addresses are episode
1's. Episode 2's map, 64 by 80 tiles, has only levels on it; what leads to its
ending is on [a page of its own](../games/keen2/systems/weapons.md). Episode
3's has [more](../games/keen3/systems/map.md).

## How it works

### Walking

The [same steps](vorticons-steps.md#the-order-of-a-step) go on here, but
he moves a quarter of a tile in each, however long it was: across, down or
both at once. [The same walls](vorticons-steps.md#moving-and-falling) stop
him, the view follows him as [in a level](vorticons-keen.md#the-view), and the
steps' sound comes while the clock's 8s and 16s are both 0 (`0xaa95`).

### What's on it

The map's [plane of objects](../formats/vorticons-levels.md) has these numbers:

| Number | What |
|---|---|
| 1 to 16 | a level's entrance |
| the same with bit 15 set | the same, and it's in the way until it's done |
| 0x14 | the ship (episodes 1 and 3) |
| 0x20, plus where it goes, plus 4 times where it is, each from 1 | a teleporter (episode 1) |
| 0xff | where Keen starts |

A button pressed on one uses it (`0xae1c`):

- **A level** starts. Once done, it's covered by tile 0x4d, or 0x4e to 0x51 if
  it's 2 by 2, and its numbers are taken away. In episode 3 those are 0x38, and
  0x34 to 0x37.
- **Episode 1's ship** shows which of its parts are missing.
- **Episode 1's teleporters** at (28, 6) and (36, 5) lead to each other, with
  16 steps of flicker at each end. The one in level 13 leads to a third, at
  (62, 37), which leads on to the one at (36, 5).

Holding Tab and left Shift lets Keen through the levels in his way.

### A level's end

| How | Then |
|---|---|
| Through the exit | the level is done |
| By episode 1's teleporter | Keen is at (62, 37), and the level isn't done |
| By a switch that shakes the earth | in episode 1 nothing more *(from the code)*; in episode 2 the game is over |
| Dead | a Keen is lost, and in episode 1 the parts found in that level: part 1 in level 4, 2 in 3, 3 in 8, 4 in 16 |

The keys are gone after any of them. A game starts with 4 Keens; a window says
how many are left as it starts, and after each death (`0x8f26`). It shows no
more than 6.

With all four parts in episode 1, or all eight cities saved in 2, the end of
any level that he doesn't die in leads to the ending
([episode 1's](vorticons-menus.md#the-ending),
[2's](../games/keen2/systems/weapons.md#the-ending)). In episode 3 the last
level does ([its ending](../games/keen3/systems/mortimer.md#the-ending)). With
no Keen left, and after the ending, the game is over.

### The game's end

The score is compared with the seven best (`0x8adf`). Above one of them, a
window asks for a name of up to 12 letters, and the scores are written to
[`SCORES`](../formats/vorticons-saves.md#scores). Then they're shown, and
the title comes back.

## In Reluva

As above. What's on the map comes from the player's `LEVEL80`; episode 1's three
teleporters' places and the levels with parts or cities are in Reluva's code,
as they are in the program's.

## Sources and checks

- **Where the facts come from:** episode 1's program, at the addresses given,
  and the same functions in 2's and 3's; the map's numbers from its file.
- **How it was checked:** in episode 1, five walks on the map, four of them at
  random, and [a whole game](vorticons-keen.md#sources-and-checks), with each
  teleporter in it, gave the same record at each step in the original and in
  Reluva, but for the clock, which goes on from what came before. So did a walk
  and a whole game in each of 2 and 3. The windows and the game's end were
  compared as pictures.
