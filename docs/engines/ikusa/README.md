# The Ikusa engine

Ikusa is the engine of Ikusabune (戦船), a Japanese studio: five Windows
libraries, `IksBase`, `IksApp`, `Iks2DGrp`, `Iks3DGrp` and `IksSnd`, which a
game's own program is built on. Reluva runs that program in its x86
emulator. Engine id `ikusa`, in `src/engines/ikusa/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Galaxy Angel](games/galaxyangel/README.md) | `galaxyangel` | Broccoli, 2002 | Windows | Japanese 1.00 | Started: plays from a new game to its endings; not yet played through by a person |

It has two sequels for Windows, Moonlit Lovers (2003) and Eternal Lovers
(2004) *(published)*. Whether they are on the same libraries hasn't been
checked.

## Where it stands

It recognises Galaxy Angel, imports it from its four CDs, checks its
files, and plays it from a new game to its endings, with its movies and sound. A data viewer shows
all that's in its archives, and lists its scenes, movies and battles. That's Reluva's first
game that isn't in a Western language, and what it needs for that is shared
code: Japanese text in the emulated PC, in the launcher, on CDs and in installers
([its plan](games/galaxyangel/PLAN.md)).

## Using it

How to import Galaxy Angel: [its page](games/galaxyangel/README.md#using-it).

## This folder

| Page | What's in it |
|---|---|
| This page | The engine and its games |
| [games/](games/) | A folder per game, for what was worked out from it: [galaxyangel](games/galaxyangel/README.md) |

A page goes in a game's folder when it was worked out from that game, and
moves up to this folder once another game is found to share it.

## Code

| Path | What |
|---|---|
| `ikusa.cpp` | The `MetaEngine` (name, recognising and importing, making an `Engine`) and the `Engine` |
| `galaxyangel/release.cpp` | Galaxy Angel's release: its files, how it's recognised, checking them |
| `galaxyangel/import.cpp` | Importing it from its CDs |
| `galaxyangel/formats/` | Readers of the archives, tables, scripts, pictures and animations, and the movies' scrambling |
| `galaxyangel/game_data.cpp` | All of its data together: the entries' names, and the lists of scenes, movies and battles |
| `galaxyangel/describe.cpp` | Any of it as lines of text, for the viewer and the tools |
| `galaxyangel/host/` | Running its program: the emulated PC (`GameProcess`), playing on it (`Player`), its controls, and going on from a saved game |
| `pages/` | The data viewer, in `reluva-viewer` |
| `metadata/` | The launcher's details of each game |
| `tools/` | `reluva-tool ikusa` commands (`reluva-tool help ikusa` lists them) |

## Tests

`reluva-tests ikusa` runs its unit tests and its engine test
(`tests/engines/ikusa/`). What they cover, and what to check by hand:
[Galaxy Angel's TESTING.md](games/galaxyangel/TESTING.md).
