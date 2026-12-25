# Commander Keen: a game from start to end, episodes 4 and 5

> **Status:** partial · **Code:** `src/engines/keen/galaxy/session.cpp`, `src/engines/keen/galaxy/episode4/messages.cpp` · **Checked against:** episode 4 running, step by step · **Confidence:** confirmed unless marked

## Overview

What comes between the levels: going into one, leaving it, losing a life, and
winning. Worked out from episode 4, whose addresses these are.

## How it works

### Starting

A new game has 3 lives and 5 shots, and starts on the map. The points
for the next life are 20,000.

### Going into a level

A window says where Keen goes, with a picture that turns as the level is
read. Then the screen fades out, and in again after the level has been
refreshed twice (`0x061a1`). Each level has a song.

### Leaving one

| How | What follows |
|---|---|
| By its exit, or with the wetsuit | the level is done: the map, its gate open and a flag set |
| With a council member | he thanks Keen, who has an answer for each; then as above |
| By the foot | the same, and [Keen flies](../games/keen4/systems/map.md#the-foot) |
| Dying | a life less. A window asks whether to try again or go to the map (`0x06632`); Escape is the map |
| With the last life | "Game Over", at most 280 ticks, and the high scores |
| From the menus | the title, another game or a saved one |

Gems are gone with every level. Points, shots and drops stay, also when he
dies.

The eighth council member rescued wins: [the
ending](galaxy-title.md#the-ending), then the high scores.

## In Reluva

As the original, but the turning picture shows each of its five parts for 8 of
the monitor's pictures, as nothing has to be read from a disk.

## Sources and checks

- **Where the facts come from:** `KEEN4E.EXE`, at the addresses given.
- **Checked:** a whole game, one lost to the last life, and dying in a level
  went the same way in both, step for step; the windows of a rescue match pixel
  for pixel in DOSBox.
- `keen.engine` starts, saves and ends a made-up game.
