# Strata: demos (`.sdem`)

> **Status:** decoded · **Code:** `src/engines/strata/app/recording.cpp` · **Checked on:** demos made by the tests · **Confidence:** from the code unless marked

## Overview

A demo is a map played, kept as what each tick of play was given: the
moves, turns and buttons, and the cheats chosen. The world is
deterministic, every random draw from its own seeded state
([random.md](../../../common/random.md)), so a demo played back through
the same map goes exactly as it went.

**Record a Demo**, the pause menu's last line, starts the map in play
again and records it; chosen again (**Stop Recording**), it writes the
demo to `demos/` in the game's save folder, as `<map>-<n>.sdem`, `n` the
first number free. A demo is one map: it's written, and ends, when the
map ends, when the player travels to another floor
([gameplay.md](../systems/gameplay.md#floors)), and when the player
loads a game, starts a map or the map again from the menu, or quits to
the title. Restarts after death go on in it. Played back, a demo that
travels ends on the tick it does.

Left at the title twenty seconds, with no key, click or motion of the
mouse, the game plays the project's demos, those in the project's own
`demos/` folder then those in the save folder's, by name, one each time,
passing by those it can't play. A key or click goes back to the title,
as does the demo's end.

## Layout

All numbers little-endian. A string is its length (4 bytes) and its
bytes, a float its 4 bytes as IEEE 754, a flag 1 byte.

| Offset | Size | Field |
|---|---|---|
| 0 | 8 | `STRATADM` |
| 8 | 4 | The format's version: 3; 2, from before crouching, and 1, from before the pack was kept, are read too |
| 12 | | The header (below) |
| | 4 | How many ticks |
| | 20 each | The ticks (below), as many as that: one with more bytes after, or fewer, is refused |

### The header

| Field | Size |
|---|---|
| The project's title | string |
| The map's name | string |
| A check of the map's file and the project's `things.ini` as they were (below) | 4 |
| The skill, 0 to 4 | 1 |
| The world's seed | 4 |
| The inventory the map was started with, as a save keeps it ([saves.md](saves.md#layout)) | |
| From version 2: the pack the map was started with: how many kinds (4 bytes, 8 at most), then each kind's thing's name (a string) and how many (1 byte, 1 to 9) | |
| Whether autoaim was on | 1 |

### A tick

| Field | Size |
|---|---|
| Forward, from -1 (back) to 1; strafe, from -1 (left) to 1; turn, in radians, counter-clockwise; look, in heights of the picture, up positive | 4 floats |
| Buttons: 1 run, 2 fire, 4 use, 8 jump, 16 centre the view, 32 use the pack's chosen item, 64 the pack's next item, 128 the one before | 1 |
| The weapon chosen, its slot from 0, or -1 for none (a signed byte) | 1 |
| The weapon after (1), before (-1) or neither (0) (a signed byte) | 1 |
| The cheats chosen before it: 1 invulnerable on or off, 2 walking through walls on or off, 4 every weapon and key, 8 kill every monster, 16 reveal the map | 1 |
| From version 3: more buttons, 1 crouch | 1 |

A tick with both the next item and the one before, a button of the
second byte that isn't one, or a weapon or cycle out of range, is
refused.

## Behaviour

The world for the first start of the map has the header's seed; each
restart after death has one made from it and the start's number,
mixed so that each start's draws differ, and never 0. The cheats are
done before their tick, as the menu does them between ticks.

The check is FNV-1a over the bytes of the map's `.smap` file, then of
`things.ini` (none, if there isn't one). A demo whose check differs, or
of another project, isn't played: it would go its own way from the
first step the map's change touches. Nothing else of the project's
changes a map's play: textures, sprites and sounds don't, nor do the
options; autoaim does, so the demo keeps it.

## In Reluva

`writeRecording`, `readRecording` and `RecordingRun`
(`src/engines/strata/app/recording.cpp`) record and play demos through
`World::tick`, starting the map again after death as the game does;
`Game::playDemo` plays one (`src/engines/strata/app/game.cpp`), under
the caption "Demo: press any key for the menu".

## Sources and checks

- **Where the facts come from:** Strata's own code; the layout is its
  own.
- **How it was checked:** `strata.unit.recordings` writes a demo with
  every field and odd floats and reads it back bit for bit, refuses it
  cut short at every byte, made longer, of another kind or version and
  with bytes out of range; records a minute and a half on each demo map
  with cheats on the way and plays it back to the same world, byte for
  byte, and another from another seed; records deaths and restarts and
  plays them back the same; and refuses a demo of another project, of a
  map or `things.ini` changed since, or of a map gone.
  `strata.unit.frontend` records from the pause menu and plays the file
  back to the tick it stopped at, and leaves the title untouched to see
  the project's demo played ([TESTING.md](../TESTING.md#automated-checks)).
