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

| Key | What | Range |
|---|---|---|
| `label` | The name in the editor | |
| `message` | What picking it up says | |
| `drop` | The thing a monster leaves when it dies, or `-` for none | A thing's type |
| `projectile` | What a monster fires, by type (`bolt`, `rocket`) | A projectile's type |
| `health` | A monster's or barrel's health | 1 to 1000000 |
| `speed` | Map units a tick | 0 to 64 |
| `radius`, `height` | Its size, in map units | 1 to 256, 1 to 512 |
| `pain_chance` | Out of 256: how often a hit makes a monster flinch | 0 to 256 |
| `pellets` | Shots a hit-scan attack fires at once | 0 to 64 |
| `damage_min`, `damage_max` | A hit-scan or projectile attack's damage | 0 to 10000, the least no more than the most |
| `melee_min`, `melee_max` | A close attack's damage | 0 to 10000, the least no more than the most |
| `splash` | A projectile's or barrel's splash radius | 0 to 1024 |
| `amount` | What an item gives: health, armour, ammunition, or a powerup's ticks | 0 to 1000000 |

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

The file is read line by line, in its order: `[name]` begins a
section, `key=value` sets something in it, and lines starting `#` or `;`
are comments. A section named twice is read as one. A section naming no
thing, a key that isn't one, a value that isn't a number where one is
wanted or is out of its range, a `drop` or `projectile` naming no such
thing, a setting before any section, and a line that is neither, is left
out with a warning naming the file and the line (`things.ini line 4:
[grunt] damage_min: 1e20 is outside 0 to 10000`); so are both ends of a
damage range whose least is more than its most. The warnings are counted
on the title screen and listed in the editor's map info. Saved games keep things by type, so a project that changes its
`things.ini` still loads its saves.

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
