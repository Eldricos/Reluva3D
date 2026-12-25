# Commander Keen 3: Keen Must Die!: Mortimer's machine and the ending

> **Status:** done · **Code:** `src/engines/keen/vorticons/episode3/mortimer.cpp`, `ending.cpp` · **Checked against:** the original running · **Confidence:** confirmed unless marked

## Overview

In level 16 Mortimer McMire sits in his Mangling Machine. Keen shoots it to
pieces, and leaving the level wins the game.

## How it works

### The talk

After the level's first step, each time it's entered, nine windows say what
the two tell each other, a letter each 6 of the monitor's pictures (`0x5705`).
Escape or Space ends it.

### The machine

It's made of tiles. The body is 9 across, from column 8, with a leg on each
side and two arms under it. The limbs' tiles kill who touches them.

| Part | What it does |
|---|---|
| Legs | stamp: down a tile each 15 ticks until they're on the ground, then up a tile each 40, as far as their rod goes (`0x50f4`) |
| Arms | the same, a tile each 35 ticks both ways, but wait 200 ticks at the bottom (`0x52f1`, `0x552e`) |
| Two cannons | shoot down, as [others do](creatures.md#cannon) |
| Two Meeps | live inside, and sing through its walls |

### Breaking it

- **A shot of Keen's breaks a spark,** for 1,000 points (`0x4e19`). With all
  six gone the legs stop, and what's beside the body bursts row by row, one
  each 30 ticks (`0x4fb6`).
- **A shot breaks the heart,** for 1,000 more (`0x4ebe`). Everything else that
  moves in the level is gone at once, the arms stop, and the body bursts from
  the top, a row each 20 ticks (`0x5063`). A few rows' time after the last, the
  level ends, and it's done.

The heart alone is enough. The screen's border flashes each time.

### The ending

In `0x5a4f`:

1. Over `LEVEL81.CK3`, Keen gets a medal: four windows of talk. Then five
   cameras in the crowd go off, each with all the colours lit up for as long as
   a click lasts and 2 of the monitor's pictures more (`0x5a08`).
2. The picture `FINALE.CK3`, and after a while a window over it, until a key.
3. The text that the program has as `ENDTEXT`.

Then comes [the game's end](../../../systems/vorticons-map.md#the-games-end).

## In Reluva

As above, but for the border
([differences](../KNOWN_DIFFERENCES.md#not-yet-as-the-original)).

## Sources and checks

- **Where the facts come from:** episode 3's program, at the addresses given.
- **How it was checked:** the machine left whole, broken up from every side and
  broken by its heart alone, step by step in the original and in Reluva: in
  [the whole
  game](../TESTING.md#the-game-files-test-with-your-own-copy-of-the-game),
  three lists made for it and seven more. The talk and the ending were compared
  as pictures, in DOSBox: the ending with a copy of level 16 that has an exit
  beside Keen.
