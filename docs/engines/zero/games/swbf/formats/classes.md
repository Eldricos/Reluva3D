# Star Wars Battlefront: classes (`entc`, `wpnc`, `ordc`, `expc`)

> **Status:** partial · **Code:** none yet · **Checked on:** English 1.0, all 1,519 classes · **Confidence:** confirmed unless marked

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

### Base classes

52 are used:

| Kind | Classes | Base classes, with how many use each |
|---|---|---|
| `entc` | 869 | `prop` 581, `soldier` 70, `Light` 33, `building` 33, `leafpatch` 22, `grasspatch` 17, `flyer` 14, `droid` 13, `hover` 12, `dusteffect` 11, `commandpost` 10, `armedbuilding` 7, `walker` 6, `godray` 6, `mine` 5, `hologram` 5, `powerupitem` 4, `animatedprop` 3, `powerupstation` 3, `commandhover` 2, `commandwalker` 2, `commandarmedanimatedbuilding` 2, `walkerdroid` 1, `rumbleeffect` 1, `vehiclespawn` 1, `vehiclepad` 1, `SoundAmbienceStreaming` 1, `SoundAmbienceStatic` 1, `destructablebuilding` 1, `trap` 1 |
| `wpnc` | 258 | `cannon` 107, `grenade` 36, `dispenser` 25, `weapon` 22, `launcher` 20, `repair` 18, `destruct` 11, `remote` 11, `melee` 5, `shield` 2, `towcableweapon` 1 |
| `ordc` | 204 | `bolt` 121, `sticky` 34, `missile` 25, `shell` 9, `beam` 7, `bullet` 4, `towcable` 1, `emitterordnance` 1, `grenade` 1, `fatray` 1 |
| `expc` | 188 | `explosion` 188 |

## In Reluva

Not read yet: [phase 2](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** the files.
- **How it was checked:** every class in every file, nested levels
  included, counted by its base class. The properties were counted in the
  same files: 37,803 of them, with 796 different names.

## Open questions

- **The properties' names.** The program's strings name 19 of the 796.
- Whether a property may come twice, and what its order means.
