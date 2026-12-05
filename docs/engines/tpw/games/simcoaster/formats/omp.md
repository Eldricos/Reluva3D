# SimCoaster: placed objects (`scape.omp`)

> **Status:** partial · **Code:** `src/engines/tpw/formats/omp.cpp` · **Checked on:** the US release's four `scape.omp` files · **Confidence:** confirmed unless marked

## Overview

Each world's folder has a `scape.omp` (`Data/levels/arabian/scape.omp`):
a short list of the world's own sounds and particles, each placed at a
point with a radius. Each names a particle effect of the particle
library ([plb.md](plb.md)) and a sound effect of the global ambient
category (`global/sound/cat_ambientSFX.map`,
[sound-maps.md](sound-maps.md)), either 0 for none *(inferred: every
number but two names one that fits where it stands)*:

| Where | Kind | Particle | Sound |
|---|---|---|---|
| Along the Arabian Nights' canyon, 10 points | 1 | | 3, the sea (`SEA1`, `SEA7`, `SEA8`) |
| Along the Land of Invention's stream, 7 | 1 | | 7, running water (`water000` to `water008`) |
| Along the Polar Zone's river, 2 | 1 | | 7 |
| Where the Polar Zone's rivers meet, 5, two of them 17 units up | 2 | 20, "WaterFall" | |
| Beside them, 1 | 1 | | 8, a waterfall (`watfall`) |
| At the entrance, by the ponds, 2 in each world | 3 | | 3 |
| The Land of Invention's far corner, 1 | 3 | | 310, the sea again, its sounds in another order |
| The Polar Zone's far side, 1 | 3 | | 7 |
| The Arabian Nights' desert, away from the canyon, 2 | 1 | 1, "Sparks" | 139 and 162: no ambient sound has either number |

The waterfall's particles and its sound standing together, and each
river's sound its own, are what settle it. The file ends with the names
of the files the numbers were defined in, as the game's programmers
named them: a particle library's and the sound events'
(`par_lib.h`, `SfxEvent.h`, `ArabianEvent.h`).

The Arabian Nights has 13 objects, the Land of Invention 10, the Polar
Zone 11, the Intro World none.

## Layout

All numbers little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `OBJ_` |
| 4 | 4 | How many objects |
| 8 | 4 | An object's size: 60 |
| 12 | | The objects |

Then an `INCL` chunk: `INCL`, how many names (3 in all four), and for
each its length with its ending zero (4 bytes) and the name. The files
end there.

### An object

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Its kind: 1 or 3 for a sound, 2 for particles; what tells 1 from 3 isn't known |
| 4 | 4 | Its particle effect, by number in `Particle/Tp2.plb`; 0 for none *(inferred)* |
| 8 | 4 | Its sound effect, by number in the global ambient category; 0 for none *(inferred)* |
| 12 | 12 | Where it is: x, y, z, signed, in thousandths of a unit, in the space of the world's models and ground ([lnd.md](lnd.md#the-cells)) |
| 24 | 4 | Its radius, in thousandths: 35, 50 or 80 units; 0 for kind 2 and for the Polar Zone's kind-3 object on its river |
| 28 | 8 | Two more numbers in thousandths: for six of the eight kind-3 objects 100 and −100 or 60 and −50 (220 and −300, 100 and −66 for the others); 0 for kind 2 and for all of kind 1 but one (100 and −100). Not worked out |
| 36 | 24 | 0 in all |

The positions are confirmed by where they fall: drawn over the world's
terrain, the kind-1 objects follow its river within a few units.

## In Reluva

`ObjectMap` (`src/engines/tpw/formats/omp.cpp`) reads the objects and
the names. The viewer's Worlds page draws each object as a dot over the
terrain and its radius as a ring (O shows or hides them): kind 1 cyan,
2 magenta, 3 yellow. `reluva-tool tpw terrain-check` reads every
world's objects and lists them, with their particles' and sounds' names
(the first sound of each); the game-files test runs it
(`tpw.gamedata.terrain`).

## Sources and checks

- **Where the facts come from:** the US release's four files (November
  2026): the records walked to the `INCL` chunk and it to each file's
  end; the positions drawn over the terrain; the numbers set beside the
  particle library's names and the ambient category's sounds.
- **How it was checked:** all four read with `reluva-tool tpw
  terrain-check`; drawn with `world-shot`. The unit tests
  (`tpw.unit.formats`) read objects built in the test, and fail cut
  ones.

## Open questions

- What tells kind 1 from kind 3: a river's sound heard along its
  points, perhaps, and a pond's at one *(guessed)*.
- The Arabian Nights' two "Sparks" objects with sounds 139 and 162,
  which no ambient sound has: the Arabian Nights' own sound events
  (`ArabianEvent.h`), perhaps, though its categories haven't them.
- The two numbers after the radius.
- How the game plays them: how loud by the radius, and whether a sound
  loops or comes now and then. Reluva doesn't play them yet
  ([PLAN.md](../PLAN.md), phase 11).
