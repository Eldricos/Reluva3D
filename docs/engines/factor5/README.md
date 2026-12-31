# The Factor 5 engine

Engine id `factor5`. It's meant for the Windows games Factor 5 made with
LucasArts, starting with the first of them, Star Wars: Rogue Squadron 3D.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Star Wars: Rogue Squadron 3D](games/rogue/README.md) | `rogue` | LucasArts, 1998 | Windows | English 1.3, one CD | Recognised and imported from its CD; not played yet ([PLAN.md](games/rogue/PLAN.md)) |

Star Wars: Episode I - Battle for Naboo is the natural next one: the same
studios, and a later game of the same kind. That it's the same engine
underneath is a guess until a copy has been looked at.

## Where it stands

Rogue Squadron 3D's install is recognised, or made from its CD, and its
files are verified. It can't be played yet: starting it says so. A
command runs its retail program in Reluva's x86 emulator, without a
window, as far as flying the first mission
([games/rogue/systems/hosting.md](games/rogue/systems/hosting.md)).

## Using it

*Import Game...* makes an install from the CD or its image
([games/rogue/README.md](games/rogue/README.md#using-it)).

## This folder

| Page | What's in it |
|---|---|
| This page | The engine, its games |
| [games/rogue/](games/rogue/README.md) | Rogue Squadron 3D: its release, its files, its plan |

What every game would share stays with Rogue Squadron's pages until a
second game is found to share it (docs/DOCUMENTATION_STANDARD.md).

## Code

In `src/engines/factor5/`:

| Path | What |
|---|---|
| `factor5.cpp` | The `MetaEngine` and, until the game is played, an `Engine` that says it can't be |
| `detection.cpp` | The releases, and finding the CD's files for an install |
| `import.cpp` | Making an install from the CD, a copy of it or its image |
| `verify.cpp` | Checking the data files are whole |
| `host/` | The retail program in the x86 emulator |
| `metadata/` | The game's record for the launcher |
| `tools/` | `reluva-tool factor5` commands (`reluva-tool help factor5` lists them) |

## Tests

`reluva-tests factor5` runs its unit tests and its engine test
(`tests/engines/factor5/`). What they cover:
[games/rogue/TESTING.md](games/rogue/TESTING.md).
