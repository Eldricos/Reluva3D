# Commander Keen: a game from start to end, episodes 4 and 5

> **Status:** done · **Code:** `src/engines/keen/galaxy/session.cpp`, `src/engines/keen/galaxy/episode4/messages.cpp`, `src/engines/keen/galaxy/episode5/messages.cpp` · **Checked against:** both episodes running, step by step · **Confidence:** confirmed unless marked

## Overview

What comes between the levels: going into one, leaving it, losing a life, and
winning. Addresses are episode 4's, with episode 5's after them.

## How it works

### Starting

A new game has 3 lives and 5 shots, and starts on the map. The points
for the next life are 20,000.

### Going into a level

A window says where Keen goes, with a picture that turns as the level is
read. Then the screen fades out, and in again after the level has been
refreshed twice (`0x061a1`, `0x0613d`). Each level has a song.

### Leaving one

| How | What follows |
|---|---|
| By its exit, or with the wetsuit | the level is done: the map, its gate open and a flag set |
| By episode 5's second exit, of level 11 | the same, but Keen is on [the moon](../games/keen5/systems/map.md#the-teleporter) |
| By its [last fuse](../games/keen5/systems/creatures.md#fuses) | Keen says that it's broken, in other words on the moon; then as by the exit |
| With a council member | he thanks Keen, who has an answer for each; then as above |
| By the foot | the same, and [Keen flies](../games/keen4/systems/map.md#the-foot) |
| Dying | a life less. A window asks whether to try again or go to the map (`0x06632`, `0x065ed`); Escape is the map |
| With the last life | "Game Over", at most 280 ticks, and the high scores |
| From the menus | the title, another game or a saved one |

Gems, and episode 5's keycard, are gone with every level. Points, shots and
drops stay, also when he dies.

Episode 4 is won with the eighth council member rescued, and 5 with the machine
of level 12 broken: [the ending](galaxy-title.md#the-ending), then the high
scores.

In episode 5 the last life is the galaxy's end instead of "Game Over" alone
(`0x0f656`): its picture flashes 18 times by its colours, then bursts into
stars, whose speeds [are in the files](../formats/galaxy-graphics.md). After
them the words stay for 1,680 ticks at most.

## In Reluva

As the originals, but the turning picture shows each of its five parts for 8 of
the monitor's pictures, as nothing has to be read from a disk.

## Sources and checks

- **Where the facts come from:** `KEEN4E.EXE` and `KEEN5E.EXE`, at the
  addresses given.
- **Checked:** a whole game of each episode, one lost to the last life, and
  dying in a level went the same way in both, step for step. The windows of a
  rescue, a fuse and a lost life match pixel for pixel in DOSBox.
- `keen.engine` starts, saves and ends a made-up game of each.
