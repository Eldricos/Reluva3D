# Platformer: saved games, high scores and preferences (`.sav`)

> **Status:** decoded · **Code:** `src/engines/platformer/formats/save.cpp`, `src/engines/platformer/frontend/game.cpp` · **Checked on:** the unit tests' and the engine test's saves · **Confidence:** Reluva's own

## Overview

Everything a game writes is in its save folder (the launcher's, for each
game), never in the game's own folder:

| File | What |
|---|---|
| `saves/slot1.sav` ... `slot6.sav` | The six saved games |
| `scores.txt` | The high-score table |
| `settings.ini` | The player's choices in Options |

## Layout

The same text as levels' ([lvl.md](lvl.md#layout)).

### A saved game

One `[saved game]` section:

| Key | What |
|---|---|
| `name` | The name it was saved under |
| `skill` | 0 Easy, 1 Normal, 2 Hard |
| `score`, `next_life` | The score, and the score of the next extra life |
| `lives`, `ammo`, `drops`, `goals` | What the player has |
| `map`, `map_x`, `map_y` | The world map the player is on, and where (pixels, the player's feet) |
| `level` | The level the player is in: going on starts it again |
| `done` | The levels finished, between commas |
| `taken` | Goal items collected, `<level>#<object's number>`, between commas |
| `saved` | When, in seconds since 1970, for the launcher's list |

A saved game needs a `map` or a `level`; one with neither, or a value
that isn't a number where one is wanted, isn't one.

### scores.txt

A `[scores]` section of up to eight lines, best first:
`<score> <goals> <name>`, the name in quotes where it has spaces. A line
that can't be read is left out.

### settings.ini

A `[preferences]` section: `sound`, `music` and `score_box`, each `0` or
`1`.

## Behaviour

Saved on the map, a game goes on from where the player stood; saved in a
level, from that level's start with what the player had when they came
in ([front-end.md](../systems/front-end.md#saved-games)). The launcher's
Continue Game lists a saved game only while its map or level is still in
the game.

## In Reluva

`parseProgress`, `writeProgress`, `parseHighScores` and `writeHighScores`
(`src/engines/platformer/formats/save.cpp`); `loadPreferences` and
`savePreferences` (`src/engines/platformer/frontend/game.cpp`). Files are
written to a new file and then put in place. `savedGames`
(`src/engines/platformer/platformer.cpp`) lists them for the launcher.

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** `platformer.unit.formats` writes and reads back
  a saved game and the scores; `platformer.unit.detection` lists saves as
  the launcher does; the engine test saves from the menu and goes on with it.
