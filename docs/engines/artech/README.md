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
| [Wheel of Fortune 2003](games/wof2003/README.md) | `wof2003` | Infogrames, 2002 | Windows | English CD, imported | Recognised and imported; its files shown in the data viewer; played by running its own program, not yet played through |

A page goes in a game's folder when it was worked out from that game, and
moves up to this folder once another game is found to share it. So far
everything was read from Wheel of Fortune 2003.

## Where it stands

Wheel of Fortune 2003's English CD is recognised and imported, and its
files are read: the data viewer shows its pictures, sprites, sounds,
movies and puzzles. The engine plays it by running its own program in
the x86 emulator, its frames in Reluva's window, the mouse and keys
passed on and its sound on the mixer
([hosting.md](games/wof2003/systems/hosting.md)). A whole game has been
played through, on a clock that repeats, by input given at set times,
and its game-files test does so; it hasn't yet been checked against the
original. The plan is
the game's [PLAN.md](games/wof2003/PLAN.md).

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
| `artech.cpp` | The `MetaEngine` (name, recognising and importing games, the launcher's hooks, making an `Engine`) and the `Engine`, which plays the game |
| `metadata/` | Each game's details for the launcher (`wof2003.ini`) |
| `detection.cpp` | The detection table, Verify Game Files' checks, and importing Wheel of Fortune 2003 from its CD ([game-files.md](games/wof2003/systems/game-files.md)) |
| `formats/` | Reading the files: the data archives ([dat.md](games/wof2003/formats/dat.md)), the sprites ([uap.md](games/wof2003/formats/uap.md)), Wheel of Fortune 2003's puzzles ([puzzles.md](games/wof2003/formats/puzzles.md)) |
| `pages/` | The data viewer, in `reluva-viewer` |
| `host/` | Wheel of Fortune 2003's program run in the x86 emulator, on drives (`game_process.cpp`), and played on a thread of its own (`player.cpp`) ([hosting.md](games/wof2003/systems/hosting.md)) |
| `tools/` | `reluva-tool artech` commands (`reluva-tool help artech` lists them) |

The archives and sprites are the libraries', likely shared by Artech's
other games *(guessed)*; their pages stay in Wheel of Fortune 2003's
folder until another game shows it.

## Tests

- `reluva-tests artech` runs its unit tests and its engine test
  (`tests/engines/artech/`).
- The game-files test (`gamedata.cmake`), with your own import of the
  CD: set `RELUVA_WOF2003` to its folder and run
  `ctest -L gamedata -R artech`. It lists the archives and the puzzles,
  decodes the movies, and runs the game's own code on a fixed clock: its
  start, and a 5-round game played through. Records are in
  `data/gamedata/english/`; see
  [games/wof2003/TESTING.md](games/wof2003/TESTING.md#the-game-files-test)
  and [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).
- What they cover, and what to check by hand: each game's TESTING.md
  ([Wheel of Fortune 2003](games/wof2003/TESTING.md)).

## Terms

- **LE, LI:** the prefixes of the names in Artech's libraries, as the
  program's own messages give them (`LE_DATA_InitDatafile`,
  `LI_FONTS_InitSystem`); what the letters stand for isn't known.
