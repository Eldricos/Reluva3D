# The Odyssey engine

Odyssey is BioWare's engine for Knights of the Old Republic, rewritten
from the Aurora engine of Neverwinter Nights (Wikipedia) *(published)*.
Reluva reimplements it natively, for a family of games; each game's pages
are in `games/`. Engine id `odyssey`, in `src/engines/odyssey/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Star Wars: Knights of the Old Republic](games/kotor/README.md) | `kotor` | BioWare, LucasArts, 2003 | Windows | None yet | Not yet recognised; its files surveyed |

Knights of the Old Republic II (Obsidian, 2004) is on the same engine
(Wikipedia), and Jade Empire (BioWare, 2005) on a changed form of it
(Gamepressure; SteamDB says Aurora) *(published)*. No copy of either
has been checked.

## Where it stands

Started from the template: it recognises nothing yet, and shows an empty
screen. The plan is in [games/kotor/PLAN.md](games/kotor/PLAN.md).

## Using it

Nothing to use yet: see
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
| `odyssey.cpp` | The `MetaEngine` (name, detection table, making an `Engine`) and the `Engine` |
| `tools/` | `reluva-tool odyssey` commands (`reluva-tool help odyssey` lists them) |

## Tests

`reluva-tests odyssey` runs its unit tests and its engine test
(`tests/engines/odyssey/`). What they cover, and what to check by hand:
[Knights of the Old Republic's TESTING.md](games/kotor/TESTING.md).
