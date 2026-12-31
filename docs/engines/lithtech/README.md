# The LithTech engine

LithTech is Monolith Productions' 3D game engine for Windows, which other
studios used too. A LithTech game is the engine's programs, two libraries
of the game's own code, and its data in `.REZ` archives. Reluva is to run
those programs in its x86 emulator. Engine id `lithtech`, in
`src/engines/lithtech/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Mini Golf Master 2](games/mgm2/README.md) | `mgm2` | eGames, 2002 | Windows | English | Added and imported, not played |

Many other games were made with LithTech, over several versions of it.
None has been looked at. The nearest is KISS: Psycho Circus, as Mini Golf
Master 2's files point to the same version *(inferred)*.
Until a second game joins, the engine says it runs one game, so the
launcher's Settings offers no *All LithTech Games*.

## Where it stands

It recognises, imports and verifies Mini Golf Master 2, and can't play it
yet. The game's page says how far that game has got:
[games/mgm2/](games/mgm2/README.md#where-it-stands).

## Using it

[Mini Golf Master 2's page](games/mgm2/README.md#using-it) says how to add
it.

## This folder

| Page | What's in it |
|---|---|
| This page | The engine and its games |
| [games/](games/) | A folder per game, for what was worked out from it |

A page goes in a game's folder when it was worked out from that game, and
moves up to this folder once another game is found to share it.

## Code

| Path | What |
|---|---|
| `lithtech.cpp` | The `MetaEngine` (name, what the launcher asks of it, making an `Engine`) and the `Engine` |
| `detection.cpp` | Recognising, importing and verifying the game |
| `formats/rez_archive.cpp` | The `.REZ` archive |
| `metadata/` | The games' details for the launcher |
| `tools/` | `reluva-tool lithtech` commands (`reluva-tool help lithtech` lists them) |

## Tests

`reluva-tests lithtech` runs its unit tests and its engine test
(`tests/engines/lithtech/`). What they cover, and what to check by hand:
[Mini Golf Master 2's TESTING.md](games/mgm2/TESTING.md).

## Terms

- **REZ:** the engine's archive, one file holding a tree of folders
  ([rez.md](games/mgm2/formats/rez.md)).
- **World:** a level, a `.DAT` file ([dat.md](games/mgm2/formats/dat.md)).
- **Client shell, object library:** the two libraries of a game's own code,
  `cshell.dll` and `object.lto`. The first draws the menus and takes the
  player's input, the second runs the world's objects.
- **Console variable:** a named setting of the engine or the game, kept as
  text ([running.md](games/mgm2/systems/running.md#settings-and-saves)).
