# The Ikusa engine

Ikusa is the engine of Ikusabune (戦船), a Japanese studio: five Windows
libraries, `IksBase`, `IksApp`, `Iks2DGrp`, `Iks3DGrp` and `IksSnd`, which a
game's own program is built on. Reluva is to run that program in its x86
emulator. Engine id `ikusa`, in `src/engines/ikusa/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Galaxy Angel](games/galaxyangel/README.md) | `galaxyangel` | Broccoli, 2002 | Windows | None yet | Not playable; its files partly worked out |

It has two sequels for Windows, Moonlit Lovers (2003) and Eternal Lovers
(2004) *(published)*. Whether they are on the same libraries hasn't been
checked.

## Where it stands

It recognises no game yet, and shows an empty screen. Galaxy Angel is
Reluva's first game that isn't in a Western language, and what that needs
is planned as shared code
([its plan](games/galaxyangel/PLAN.md)).

## Using it

Nothing to use yet. [Galaxy Angel's page](games/galaxyangel/README.md) will
say how to add it.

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
| `ikusa.cpp` | The `MetaEngine` (name, detection table, making an `Engine`) and the `Engine` |
| `tools/` | `reluva-tool ikusa` commands (`reluva-tool help ikusa` lists them) |

## Tests

`reluva-tests ikusa` runs its unit tests and its engine test
(`tests/engines/ikusa/`). What they cover, and what to check by hand:
[Galaxy Angel's TESTING.md](games/galaxyangel/TESTING.md).
