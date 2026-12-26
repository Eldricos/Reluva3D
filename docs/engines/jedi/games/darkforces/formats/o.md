# Dark Forces: what stands in a level (`.o`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/objects.cpp` · **Checked on:** all 14 in the copy at hand (4,742 objects) · **Confidence:** layout confirmed; what the program does with it from the code unless marked

## Overview

A level's enemies, items, scenery and sounds, and where the player starts,
as text. First come lists of the files they use, then the objects.

## Layout

In `DARK.EXE`: `0x14aca`. The reader of lines (`0x15e9c`) makes every letter
a capital, cuts a line at `//`, and passes over every line from one with
`/*` to one with `*/`, both included. Numbers are kept as a level's are
([lev.md](lev.md#layout)).

### Lists

After `O 1.1`, in any order, each a line with a count and then a line for
each file. Lines of any other kind are passed over.

| Count | Each | Files | One that can't be found is |
|---|---|---|---|
| `PODS` | `POD:` | [`.3do`](3do.md) | `default.3do` |
| `SPRS` | `SPR:` | [`.wax`](wax.md) | `default.wax` |
| `FMES` | `FME:` | [`.fme`](fme.md) | `default.fme` |
| `SOUNDS` | `SOUND:` | [`.voc`](voc.md) | Not traced |

### Objects

`OBJECTS` n, then as many of this line, some with a sequence after it:

`CLASS:` kind `DATA:` n `X:` x `Y:` y `Z:` z `PCH:` a `YAW:` a `ROL:` a `DIFF:` n

| Part | What |
|---|---|
| `CLASS:` | `SPRITE` (2,890), `FRAME` (1,358), `3D` (223), `SAFE` (163, places to come back to after dying), `SOUND` (72) or `SPIRIT` (36, nothing to see: the player's start) |
| `DATA:` | Which file of the kind's list, from 0 |
| `X:`, `Y:`, `Z:` | Where: `Y` is its height, and grows downwards |
| `PCH:`, `YAW:`, `ROL:` | How it's turned, in degrees; kept as degrees times 45.5111, cut off, so a whole turn is 16,383 |
| `DIFF:` | 1, 2, 3 for being there from that difficulty up, and -1, -2, -3 up to that one |

A line needs its kind, number, place and first angle; one with less is
passed over. An object in no sector is left out of the level.

### Sequences

Between a line with `SEQ` and one with `SEQEND`, a setting a line, read at
`0x1582e`: a name, and up to five words. Those the files have:

| Setting | How many | What *(published)* |
|---|---|---|
| `LOGIC:`, `TYPE:` | 4,985 | What it is and how it behaves: an enemy, an item, scenery. An object may have several |
| `RADIUS:`, `HEIGHT:` | 250 | Its size, to walk into; without them, that of its picture or model *(from the code)* |
| `DELAY:`, `INTERVAL:`, `MIN_DIST:`, `MAX_DIST:`, `MAX_ALIVE:`, `NUM_TERMINATE:` | 430 | For `LOGIC: GENERATOR`, which makes enemies: when it starts and how often, how near and far from the player, how many at once and in all. Without them it's 0 seconds, some 20, 60 units, 200, 4 and no end *(from the code)* |
| `WANDER_TIME:` | How long what it makes stays awake ([enemies.md](../systems/enemies.md#generators)) *(from the code)* |
| `BOSS:` | 18 | Its death moves the elevator named `boss` to its next stop (`mohc`, for the last Dark Trooper) |
| `EYE:` | 14 | The player sees from it |
| `MASTER:` | 11 | `OFF` for one that waits for a script |
| `VUE:`, `VUE_APPEND:`, `PAUSE:` | 25 | The path it moves by, another after it, and waiting at the start of each ([vue.md](vue.md#behaviour)) *(confirmed)* |
| `FLAGS:`, `D_PITCH:`, `D_YAW:`, `D_ROLL:` | 10 | How a thing with `LOGIC: UPDATE` turns and falls by itself ([enemies.md](../systems/enemies.md#things-that-drift)) *(confirmed)* |
| `FRAME_RATE:` | 1 | Of its path *(confirmed)* |

## In Reluva

- `parseObjects` (`src/engines/jedi/formats/objects.h`) reads one, keeping
  every setting as it's written. It refuses fewer objects than the count.
- The data viewer's *Levels* page shows them on the map, a colour for each
  kind, and its *Texts* page the file.
- `loadScene` (`src/engines/jedi/world/scene.h`) puts them in their sectors, the
  smallest where some overlap (`0x5a044`). It refuses a level with one that isn't
  in its kind's list.
- `reluva-tool jedi formats <install> o` reads them all.
- What the logics do is in [enemies.md](../systems/enemies.md) and
  [fighting.md](../systems/fighting.md#items).

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the addresses given; the
  files; and the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** all 14 read, with as many objects as they say;
  shown on the maps, where they stand in rooms; and `jedi.unit.texts`, on
  one made in the test, whole, wrong in several ways, and damaged. The
  levels are ones a fan has changed.
