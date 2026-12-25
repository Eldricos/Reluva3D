# Strata: the things and `things.ini` (`.ini`)

> **Status:** decoded · **Code:** `src/engines/strata/game/things.cpp` · **Checked on:** the built-in things, and the demo's maps · **Confidence:** from the code unless marked

## Overview

Everything on a map that isn't a wall or a sector is a *thing*: the
player's start, monsters, items, weapons, keys, decorations, terminals
and teleport destinations. Their kinds are the engine's own; a map names
them by type ([smap.md](smap.md#things)), and a project changes their
numbers and words in its `things.ini`. The editor's **Things** list
shows each by its label, in its category.

## Layout

### The built-in things

| Category | Types |
|---|---|
| Places | `player1` (where the player starts), `teleport_dest` (where teleporters go, by its tag) |
| Monsters | `grunt` (rifle), `enforcer` (scattergun), `crawler` (claws), `stalker`, `drone` (plasma bolts, floats), `brute` (rockets; the demo's boss) |
| Items | `health_bonus`, `stimpack`, `medkit`, `armor_bonus`, `armor_light`, `armor_heavy`, `clip`, `bullet_box`, `shells`, `shell_box`, `cell`, `cell_pack`, `rocket_ammo`, `rocket_box`, `backpack`, `scattergun`, `autorifle`, `plasma_gun`, `launcher`, `key_red`, `key_blue`, `key_yellow`, `suit` (the floors can't hurt), `scanner` (the whole automap), `shield` (invulnerable for a time), `adrenaline` (health, and strong fists) |
| Decorations | `barrel` (explodes when shot), `lamp`, `column`, `plant`, `crate`, `hanging_light`, `pipes` (both hanging from the ceiling), `blood_pool`, `bones`, `torch`, `dead_grunt`, `dead_enforcer`, `dead_crawler`, `dead_drone`, `terminal` (shows its tag's message when used) |

`reluva-tool strata sprites` draws them all on one sheet.

### `things.ini`

A section a thing, by its type, with any of these keys; what isn't given
stays as it is:

| Key | What |
|---|---|
| `label` | The name in the editor |
| `message` | What picking it up says |
| `drop` | The thing a monster leaves when it dies, or `-` for none |
| `projectile` | What a monster fires, by type (`bolt`, `rocket`) |
| `health` | A monster's health, or what an item gives |
| `speed` | Map units a tick |
| `radius`, `height` | Its size, in map units |
| `pain_chance` | Out of 256: how often a hit makes a monster flinch |
| `pellets` | Shots a hit-scan attack fires at once |
| `damage_min`, `damage_max` | A hit-scan or projectile attack's damage |
| `melee_min`, `melee_max` | A close attack's damage |
| `splash` | A projectile's or barrel's splash radius |
| `amount` | What an item gives: health, armour, ammunition, or a powerup's ticks |

```ini
[grunt]
label=Guard
health=40
drop=-

[medkit]
amount=30
message=Picked up a field kit.
```

## Behaviour

A section naming no thing, a key that isn't one, or a value that isn't
a number where one is wanted, is left out with a warning, which the
title screen counts and the editor's map info lists. Saved games keep
things by type, so a project that changes its `things.ini` still loads
its saves.

## In Reluva

`ThingCatalog` (`src/engines/strata/game/things.cpp`) holds the built-in
things, their frames and their states; `ThingCatalog::applyOverrides`
reads `things.ini`. Each thing's frames are drawn by the engine
([content.md](../systems/content.md#sprites)) until the project's
`sprites/` has one of the same name.

## Sources and checks

- **Where the facts come from:** Strata's own code; the things, their
  names and their numbers are its own.
- **How it was checked:** the `strata.unit.world` tests play the demo's
  maps with them ([TESTING.md](../TESTING.md#unit-tests)).
