# Star Wars Battlefront: classes (`entc`, `wpnc`, `ordc`, `expc`)

> **Status:** partial · **Code:** `src/engines/zero/formats/property_names.cpp` · **Checked on:** English 1.0, all 1,519 classes · **Confidence:** confirmed unless marked

## Overview

What a battle is made of: soldiers, vehicles, buildings and props (`entc`),
weapons (`wpnc`), what they shoot (`ordc`) and explosions (`expc`). Each is
a chunk of a [`ucfb` file](ucfb.md) naming a base class, whose behaviour
is in the program, and the properties that differ from it *(inferred)*.

## Layout

| Chunk | Holds |
|---|---|
| `BASE` | The base class's name, ending in 0 |
| `TYPE` | The class's own name, ending in 0 |
| `PROP`, any number | A property: its name [hashed](ucfb.md#hashed-names), 4 bytes, then its value as text, ending in 0 |

A class may have the same property more than once (6,520 of the 37,803 are
repeats), so their order matters: some start a section that the next ones
belong to (`BUILDINGSECTION`, `CHUNKSECTION`) *(published)*.

### The properties' names

Of the 796 different hashes, 789 have a name in Reluva's table, each with
how it's known:

| Source | Names | What |
|---|---|---|
| Documented | 727 | In the documentation of Battlefront II's mod tools, or its community's additions to it *(published)* |
| Fitted | 43 | Put together from the documented names' words. The hash agrees, and the meaning fits the values and the properties beside it (`EnemyColor`, 240 30 30) *(inferred)* |
| Misspelt | 5 | A documented name with a letter wrong in the game's files (`AimerYawLimts`) *(inferred)* |
| Marked out | 14 | A known name behind `\\` or `--`, meant to leave the line out, but taken as part of the name *(inferred)* |

The original would look for a misspelt or marked-out name only if its
program had the same mistake, so those lines most likely do nothing
*(inferred)*.

The other 7 are used 29 times in all:

| Hash | Uses | In | Values |
|---|---|---|---|
| 0x168ad1d6 | 10 | `cannon`, `weapon` | 1 |
| 0xc7af6c62 | 8 | `dispenser` | 0 |
| 0xf2aa4a90 | 6 | `flyer`, `walker` | Three numbers: 0.0 8.0 0.0 |
| 0xf07b5b62 | 2 | `commandwalker` | -0.9 0.9 |
| 0x3a714b27 | 1 | `commandwalker` | `imp_walk_atat1` |
| 0xed895ee0 | 1 | `walkerdroid` | 0.1 |
| 0xf31d1478 | 1 | `prop` | 1 |

### Base classes

52 are used:

| Kind | Classes | Base classes, with how many use each |
|---|---|---|
| `entc` | 869 | `prop` 581, `soldier` 70, `Light` 33, `building` 33, `leafpatch` 22, `grasspatch` 17, `flyer` 14, `droid` 13, `hover` 12, `dusteffect` 11, `commandpost` 10, `armedbuilding` 7, `walker` 6, `godray` 6, `mine` 5, `hologram` 5, `powerupitem` 4, `animatedprop` 3, `powerupstation` 3, `commandhover` 2, `commandwalker` 2, `commandarmedanimatedbuilding` 2, `walkerdroid` 1, `rumbleeffect` 1, `vehiclespawn` 1, `vehiclepad` 1, `SoundAmbienceStreaming` 1, `SoundAmbienceStatic` 1, `destructablebuilding` 1, `trap` 1 |
| `wpnc` | 258 | `cannon` 107, `grenade` 36, `dispenser` 25, `weapon` 22, `launcher` 20, `repair` 18, `destruct` 11, `remote` 11, `melee` 5, `shield` 2, `towcableweapon` 1 |
| `ordc` | 204 | `bolt` 121, `sticky` 34, `missile` 25, `shell` 9, `beam` 7, `bullet` 4, `towcable` 1, `emitterordnance` 1, `grenade` 1, `fatray` 1 |
| `expc` | 188 | `explosion` 188 |

## In Reluva

Only the names are there: `findPropertyName` gives a hash's, with its
source. `reluva-tool zero properties` lists the properties of every class
in a folder, and with `unnamed` those without a name. Nothing uses the
classes yet.

## Sources and checks

- **Where the facts come from:** the files, and for the names
  [the mod tools' documentation](https://sites.google.com/site/swbf2modtoolsdocumentation),
  which is about Battlefront II (2005): its pages on the classes'
  parameters, the sound hooks and a commented hover tank.
- **How it was checked:** every class in every file, nested levels
  included. The 67,000 words and parts of words tried from the
  documentation would match one of the 796 hashes by chance once in 80
  tries of the whole lot. The combinations tried for the rest, 130 million,
  would give a match or two by chance, so only those that made sense where
  they were found were kept.

## Open questions

- The seven names above.
- What each property does, in this game rather than the next.
