# Strata: saved games and options (`.ssav`)

> **Status:** decoded · **Code:** `src/engines/strata/app/saves.cpp` · **Checked on:** saves made by the tests · **Confidence:** from the code unless marked

## Overview

Saved games are in the game's save folder (the launcher's
`GameTarget::savePath`), a file each: `slot1.ssav` to `slot8.ssav` for
the menu's eight slots, `quick.ssav` for the quicksave (F6) and
`auto.ssav` for the autosave made at the start of every map. Beside them,
`options.ini` keeps the game's Options menu. **Continue Game** in the
launcher lists the saves of the project being started, newest first.

## Layout

All numbers little-endian. A string is its length (4 bytes) and its
bytes, a float its 4 bytes as IEEE 754, a flag 1 byte.

| Offset | Size | Field |
|---|---|---|
| 0 | 8 | `STRATASV` |
| 8 | 4 | The format's version: 1 |
| 12 | | The header (below) |
| | | The inventory the player started the map with: health, armour, ammunition, weapons, keys, the weapon in hand |
| | | The world |

### The header

| Field | Size |
|---|---|
| The label the menus show: the map's title, the skill and the time played | string |
| The map's name (`map01`) | string |
| The map's title | string |
| The project's title | string |
| The skill, 0 to 4 | 1 |
| The episode, from 0 | 2 |
| The ticks played on the map | 4 |
| When it was written, seconds since 1970 | 8 |

### The world

What play has changed of the map, and everything moving on it: the
time, the random state, the skill and the totals; each sector's heights,
light and what's moving it; each wall's flags, special, tag and
textures; the movers and the switches due to go back; every actor, by
its thing's type, with its state, place, speed, health, target and
timers; and the player's armour, ammunition, weapons, keys, powerups,
view and counts. The map's shape isn't saved: it's read from its
`.smap`, and each part's count is saved to check it's the same map.

### `options.ini`

An `[options]` section: `detail` (0 low, 1 high, 2 full), `fov` (60 to
120), `sensitivity` (1 to 10), `invert_mouse`, `always_run`, `autoaim`,
`mouse_look`, `crosshair`, `show_fps`, `effects_volume` and
`music_volume` (0 to 100).

## Behaviour

A save is written to a new file first, then over the old one, so a
failed save leaves the last one as it was. A save of another project is
left out of the lists; a save whose map has changed shape since, or a
damaged one, is refused when loaded, saying so, and the game goes on as
it was. Loading starts the save's map afresh from its file, then puts
back the world; the player's starting inventory is kept so that dying
starts the map again as it was first entered.

## In Reluva

`writeSave`, `readSave`, `readSaveHeader` and `listSaves`
(`src/engines/strata/app/saves.cpp`); the world's part is `World::sync`
(`src/engines/strata/game/world.cpp`). The Save and Load menus show each
slot's label, map and time ([interface.md](../systems/interface.md#menus)).

## Sources and checks

- **Where the facts come from:** Strata's own code; the layout is its
  own.
- **How it was checked:** `strata.unit.world` saves a world in the middle
  of a fight, loads it into a new one and plays both on, checking they
  stay the same tick for tick, and refuses a save of another map;
  `strata.engine` quicksaves and continues from it
  ([TESTING.md](../TESTING.md#automated-checks)).
