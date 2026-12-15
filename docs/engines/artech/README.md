# The Artech engine

Engine id `artech`, in `src/engines/artech/`, for games built on Artech
Studios' own libraries: their data files start with the word `Artech`,
and the program's messages name its parts `LE_*` and `LI_*`. First game:
Wheel of Fortune 2003 (Infogrames, 2002), game id `wof2003`. It's meant
for a family of games: Artech's other games of the time may be built on
the same libraries *(guessed)*, so each game's pages are in `games/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Wheel of Fortune 2003](games/wof2003/README.md) | `wof2003` | Infogrames, 2002 | Windows | English CD, imported | Recognised and imported; its files shown in the data viewer; its program runs into a game, not yet played |

A page goes in a game's folder when it was worked out from that game, and
moves up to this folder once another game is found to share it. So far
everything was read from Wheel of Fortune 2003.

## Where it stands

Wheel of Fortune 2003's English CD is recognised and imported, and its
files are read: the data viewer shows its pictures, sprites, sounds,
movies and puzzles. Its own program runs in the x86 emulator, with no
window, through its intro movies to the main menu, and given clicks
and keys through a game's set-up to the first puzzle, with its sound
and fonts ([hosting.md](games/wof2003/systems/hosting.md)); it isn't
played yet,
so the engine shows the data viewer. The plan is the
game's [PLAN.md](games/wof2003/PLAN.md).

## Using it

Each game's page says how to add it and play it:
[Wheel of Fortune 2003](games/wof2003/README.md#using-it).

## This folder

| Page | What's in it |
|---|---|
| This page | The engine, its games, where its code goes, and its tests |
| [games/wof2003/](games/wof2003/README.md) | Wheel of Fortune 2003: its plan, formats, systems, known differences, unconfirmed items, testing and how it was worked out |

## Code

| Path | What |
|---|---|
| `artech.cpp` | The `MetaEngine` (name, recognising and importing games, making an `Engine`) and the `Engine` |
| `detection.cpp` | The detection table, and importing Wheel of Fortune 2003 from its CD ([game-files.md](games/wof2003/systems/game-files.md)) |
| `formats/` | Reading the files: the data archives ([dat.md](games/wof2003/formats/dat.md)), the sprites ([uap.md](games/wof2003/formats/uap.md)), Wheel of Fortune 2003's puzzles ([puzzles.md](games/wof2003/formats/puzzles.md)) |
| `pages/` | The data viewer, in `reluva-viewer` |
| `host/` | Wheel of Fortune 2003's program run in the x86 emulator, on drives ([hosting.md](games/wof2003/systems/hosting.md)) |
| `tools/` | `reluva-tool artech` commands (`reluva-tool help artech` lists them) |

The archives and sprites are the libraries', likely shared by Artech's
other games *(guessed)*; their pages stay in Wheel of Fortune 2003's
folder until another game shows it.

## Tests

- `reluva-tests artech` runs its unit tests and its engine test
  (`tests/engines/artech/`).
- A game-files test, when it has one: see
  [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).
- What they cover, and what to check by hand: each game's TESTING.md
  ([Wheel of Fortune 2003](games/wof2003/TESTING.md)).

## Terms

- **LE, LI:** the prefixes of the names in Artech's libraries, as the
  program's own messages give them (`LE_DATA_InitDatafile`,
  `LI_FONTS_InitSystem`); what the letters stand for isn't known.
