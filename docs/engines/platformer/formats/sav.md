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
| `done` | The levels finished, and the marks of the exits they were left by ([objects.md](../systems/objects.md#the-world-map)), between commas |
| `taken` | Goal items collected, each `<level>#<x>,<y>`, the goal's tile, between spaces |
| `place` | The name of the level or map it was saved in, as the menus and the launcher show it |
| `assisted` | `1` when Lives Never Run Out has kept the game going, so that its score goes in no high-score table; `0` |
| `saved` | When, in seconds since 1970, for the launcher's list |

A saved game needs a `map` or a `level`; one with neither, or a value it
can't have (a number out of its range, `assisted` other than `0` or `1`,
or a level named as the game doesn't take names, [lvl.md](lvl.md#overview)),
isn't one. The name and the place are kept to their first 40 characters,
as they're written and as they're read, cut between characters, not in
one. A save without `place` is shown with its level's file name, or its
map's; one without `assisted` wasn't helped.

### scores.txt

A `[scores]` section of up to eight lines, best first:
`<score> <goals> <name>`, the name in quotes where it has spaces. A line
that can't be read is left out.

### settings.ini

A `[preferences]` section:

| Key | What |
|---|---|
| `sound_volume`, `music_volume` | 0, 25, 50, 75 or 100, in percent; 0 is Off |
| `score_box` | `1` shown, `0` not |
| `game_speed` | 100, 85 or 70, in percent |
| `endless_lives` | `1` Lives Never Run Out on, `0` off |
| `key_symbols` | `1` Key Symbols on, `0` off |
| `fades` | `1` Screen Fades on, `0` off |

All of them are written each time one changes. A volume between the
levels is taken as the nearest (from 13 to 37, 25); one out of 0 to 100,
or a speed or a flag that isn't one of these, leaves the default: the
volumes 100, the score box, Key Symbols and Screen Fades on, the speed
100 and Lives Never Run Out off. `sound` and `music`, each `0` or `1`, are read as Off
and 100% where there's no `sound_volume` or `music_volume`.

## Behaviour

Saved on the map, a game goes on from where the player stood, while that
spot is still inside the map and out of its walls (tiles solid all
round); if the map has changed so that it isn't, from the map's start.
Saved in a level, it goes on from that level's start with what the player
had when they came in
([front-end.md](../systems/front-end.md#saved-games)). The launcher's
Continue Game lists a saved game only while its map or level is still in
the game, as its name (or "Saved Game") and, after a colon, its place,
difficulty and score: "Before the cave: Cave Mouth, Hard, score 1200".

## In Reluva

`parseProgress`, `writeProgress`, `parseHighScores` and `writeHighScores`
(`src/engines/platformer/formats/save.cpp`); `loadPreferences` and
`savePreferences` (`src/engines/platformer/frontend/game.cpp`). Files are
written to a new file and then put in place. `savedGames`
(`src/engines/platformer/platformer.cpp`) lists them for the launcher.

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** `platformer.unit.formats` writes and reads back
  a saved game, with and without `place` and `assisted`, and the scores,
  and writes settings.ini and reads it back, reads one with the old
  `sound` and `music`, one with a volume between the levels and one with
  values it can't have; `platformer.unit.detection` lists saves as the
  launcher does; the engine test saves from the menu and goes on with it,
  and sees settings.ini written from Options.
