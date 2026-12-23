# The iShell engine

iShell is Tribeworks' authoring tool for interactive titles, built on
QuickTime; its runtime plays titles whose elements, events and commands
are text documents. Reluva plays those documents itself. Engine id
`ishell`, in `src/engines/ishell/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [The Crystal Key](games/crystalkey/README.md) | `crystalkey` | DreamCatcher Interactive, 1999 | Windows | English 1.1 | Plays from a new game to its ending; compared in part with a recording of the original |

iShell made other titles, for Windows and the Macintosh. None has been
looked at.

## Where it stands

The Crystal Key's page says how far it has got:
[games/crystalkey/](games/crystalkey/README.md#where-it-stands).

## Using it

[The Crystal Key's page](games/crystalkey/README.md#using-it) says how to
add it.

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
| `ishell.cpp` | The `MetaEngine` (name, making an `Engine`) and the `Engine` |
| `detection.cpp` | The releases it recognises, importing them, and checking an install's files |
| `saves.cpp` | Writing the saved games, and listing them for the launcher |
| `formats/` | Reading the documents and their archive |
| `game/` | The runtime: elements, events, commands, drawing |
| `pages/` | The data viewer: documents, places, and pictures, films and sounds |
| `metadata/` | What the launcher says of each game |
| `tools/` | `reluva-tool ishell` commands (`reluva-tool help ishell` lists them) |

QuickTime's files are read by shared code:
[movies](../../common/video/quicktime.md), [pictures](../../common/video/pict.md)
and [sounds](../../common/audio/aiff.md).

## Tests

`reluva-tests ishell` runs its unit tests and its engine test
(`tests/engines/ishell/`). What they cover, and what to check by hand:
[The Crystal Key's TESTING.md](games/crystalkey/TESTING.md).
