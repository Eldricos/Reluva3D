# Commander Keen 3: Keen Must Die!: creatures

> **Status:** done · **Code:** `src/engines/keen/vorticons/episode3/episode_world.cpp`, `episode_creatures.cpp`, `src/engines/keen/vorticons/world_creatures.cpp` · **Checked against:** the original running, step by step · **Confidence:** confirmed unless marked

## Overview

What moves in episode 3's levels besides Keen: the Vorticons at home, their
neighbours, toys, platforms and cannons. The last level's machine has
[its own page](mortimer.md). Speeds and "by chance" are as on
[episode 1's page](../../../systems/vorticons-creatures.md).

## How it works

### Numbers in a level

Read at `0x3a91`, in the order that episode 1's are:

| Number | What | How many | Touches Keen |
|---|---|---|---|
| 1, 11 | a Vorticon; none is an 11 | 115 | kills him |
| 2 | a youth | 46 | stuns him |
| 3 | a mother | 22 | shoves him; her fire kills |
| 4 | a Meep | 12 | shoves him; its song kills |
| 5 | a VortiNinja | 43 | kills him |
| 6 | a Foob | 42 | dies |
| 7 | a ball | 25 | carries him |
| 8 | a jack | 4 | kills him |
| 9, 10 | a platform that goes across, or up and down | 13, 12 | carries him |
| 12, 13 | the sparks and the heart of [the machine](mortimer.md) | 6, 1 | nothing |
| 14, 15 | a cannon that shoots right, or down | 22, 13 | its shots kill |
| 16 to 18 | the machine's legs, left arm and right arm | 2, 1, 1 | |
| 255 | Keen | one a level, but two in level 9 | |

### Vorticon and youth

As [episode 2's](../../keen2/systems/creatures.md#vorticon), but a youth only
dies by a shot of Keen's.

### Mother

Five shots of Keen's kill her (`0x440c`). She walks at 50, turning at walls
and at edges. By chance she stops and turns round, breathes in for 30 ticks,
breathes fire that way, and goes on once over 50 have passed (`0x44b9`). The
fire flies at 150, and through other mothers.

### Meep

One shot of Keen's kills it (`0x4746`). It walks at 65, and starts half a tile
lower than its number is. By chance, or with nothing under it, it stops for
60 ticks, sings, and goes on once over 80 have passed (`0x47d3`). Its song
flies at 200, through walls (`0x48d2`), until it's far from the view.

### VortiNinja

Four shots of Keen's kill it. It stands where it is, facing him (`0x48f7`).
While he's no more than 5 tiles higher or lower, by a chance three times as
likely as the usual one, it leaps at him: at 250, with up to 350 upwards
(`0x499d`).

### Foob

Any shot kills it, and so does Keen by touching it, which does him nothing. It
walks at 50 (`0x4a0c`). In sight, and by a chance twice as likely as the usual
one, it takes fright for 24 ticks (`0x4b2c`), then runs from him at 250
(`0x4ad8`). At a wall it stops dead, but turned round. It walks again once it
has been away from the view.

### Ball and jack

Each flies at 400 across and as much up or down, towards Keen at first, and is
thrown back by walls (`0x4c0b`, `0x4bbd`). Shots do nothing to them.

### Platform

At 75 to a wall, where it waits for 75 ticks; but at the bottom it turns at once
(`0x4c47`, `0x4cca`). It never sleeps.

### Cannon

Every 400 ticks, wherever the view is, it shoots at 400 (`0x4d34`, `0x4d9b`).

### Shoving

Keen comes out on the side of a mother or a Meep that his middle is on
(`0x6877`). What he was going to move down in that step he moves twice.

## In Reluva

As above.

## Sources and checks

- **Where the facts come from:** episode 3's program, at the addresses given;
  the counts from its levels. Its
  [sprites](../../../formats/vorticons-graphics.md) have names: `GRUNT` for the
  Vorticon, `YOUTH`, `WOMAN` for the mother, `MEEP`, `NINJA`, `FOOB`, `BALL`
  and `JACK`. The program's texts have the Foobs and the VortiNinja.
- **How it was checked:** 64 lists of keys, most of them made at random and
  some on each level, and [a whole
  game](../TESTING.md#the-game-files-test-with-your-own-copy-of-the-game), went
  the same way at every step in the original and in Reluva.
