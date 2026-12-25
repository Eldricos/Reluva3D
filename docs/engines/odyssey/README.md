# The Odyssey engine

Odyssey is BioWare's engine for Knights of the Old Republic, rewritten
from the Aurora engine of Neverwinter Nights (Wikipedia) *(published)*.
Reluva reimplements it natively, for a family of games; each game's pages
are in `games/`. Engine id `odyssey`, in `src/engines/odyssey/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Star Wars: Knights of the Old Republic](games/kotor/README.md) | `kotor` | BioWare, LucasArts, 2003 | Windows | US 1.0; others as unknown releases | Recognised and imported from its CDs' files, not played yet; its archives, tables, strings and GFF structures read, and its order of search followed |

Knights of the Old Republic II (Obsidian, 2004) is on the same engine
(Wikipedia), and Jade Empire (BioWare, 2005) on a changed form of it
(Gamepressure; SteamDB says Aurora) *(published)*. No copy of either
has been checked.

## Where it stands

It reads Knights of the Old Republic's archives, tables, strings and GFF
structures, and finds a resource in the order the game's program does;
each is checked over every file of the US 1.0 install. It recognises the
game, imports it from its CDs' files and verifies them, but shows an
empty screen. The plan is in
[games/kotor/PLAN.md](games/kotor/PLAN.md).

## Using it

The game can be added and imported, but not played: see
[Knights of the Old Republic's page](games/kotor/README.md#using-it).

## This folder

| Page | What's in it |
|---|---|
| This page | The engine and its games |
| [games/](games/) | A folder per game, for what was worked out from it: [kotor](games/kotor/README.md) |

A page goes in a game's folder when it was worked out from that game, and
moves up to this folder once another game is found to share it.

## Code

| Path | What |
|---|---|
| `odyssey.cpp` | The `MetaEngine` (name, detection, import, the launcher's hooks, making an `Engine`) and the `Engine` |
| `metadata/` | Each game's details for the launcher (`kotor.ini`) |
| `formats/` | The family's formats, each read by a class of its own: the resource types (`resource_type.*`), the key and its BIFs (`key.*`), ERF (`erf_archive.*`) and RIM (`rim_archive.*`) archives on the base they share (`resource_archive.*`), GFF (`gff.*`), 2DA (`two_da.*`) and the string table (`talk_table.*`) |
| `kotor/` | Knights of the Old Republic's own code: its releases and Verify Game Files (`detection.*`), its import from the CDs (`import.*`), its order of search (`resources.*`), its aliases (`aliases.*`), its ini read as its program reads it (`game_ini.*`), and a folder as it lists one (`game_folder.*`) |
| `tools/` | `reluva-tool odyssey` commands (`reluva-tool help odyssey` lists them); `checks.*` holds what they share |

## Tests

`reluva-tests odyssey` runs its unit tests and its engine test
(`tests/engines/odyssey/`); with the game's install in `RELUVA_KOTOR`,
ctest runs the game-files test too
(`tests/engines/odyssey/gamedata.cmake`). What they cover, and what to
check by hand: [Knights of the Old Republic's
TESTING.md](games/kotor/TESTING.md).
