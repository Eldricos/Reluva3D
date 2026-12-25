# Commander Keen 2: The Earth Explodes: weapons, cities and endings

> **Status:** done · **Code:** `src/engines/keen/vorticons/episode2/episode_world.cpp`, `episode_map.cpp`, `ending.cpp` · **Checked against:** the original running · **Confidence:** confirmed unless marked

## Overview

Eight of the mothership's levels have a weapon aimed at a city on earth: the
story's Tantalus Rays. The game is won by breaking all eight, and lost,
whatever else was done, by setting one off.

## How it works

### The cities

Levels 4, 6, 7, 9, 11, 13, 15 and 16 have one each, in that order in
[the saved games](../../../formats/vorticons-saves.md) and in the status
window, which has their names.

- **Whatever touches the weapon's spark saves the city** (`0x4716`), even
  Keen himself, who can then leave with the weapon whole.
- **A shot of Keen's breaks the spark,** which gives 10,000 points. The
  weapon then goes to pieces, one each 40 ticks for 11 of them: what held
  the spark, both sides, the stem, the barrel from the left on, and
  last the end that points at the earth (`0x4860`). The screen's border flashes.
- **Dying** in the level takes the city back.

After any level that Keen comes out of, all eight saved leads to the ending.

### The button

Each weapon has a [switch](../../../systems/vorticons-tiles.md#switches) of its
own, which sets it off. The view shakes, a word comes, and the earth explodes
(`0x4bb3`): the beam flies from the mothership to it, over
`LEVEL81.CK2`, then nine blasts, a ring and clouds. Their places and times
are lists in the program (data `0x2756` and `0x27f4` on). The game is over.

The same is shown when the last Keen dies.

### The ending

In `0x5179`:

1. Keen's ship flies home, over `LEVEL81.CK2`, and the mothership limps away.
   Escape as the ship flies skips the rest.
2. At home, over the picture `FINALE.CK2`: four windows of talk, and that it
   goes on in the next episode.
3. The text that the program has as `ENDTEXT`.

Then comes [the game's end](../../../systems/vorticons-map.md#the-games-end),
whose window says how many cities were saved.

## In Reluva

As above, but for the border
([differences](../KNOWN_DIFFERENCES.md#not-yet-as-the-original)).

## Sources and checks

- **Where the facts come from:** episode 2's program, at the addresses given.
- **How it was checked:** the weapons in [the whole
  game](../TESTING.md#the-game-files-test-with-your-own-copy-of-the-game) and
  in lists of keys on level 4, step by step. The explosion and the ending were
  compared as pictures, in DOSBox.
