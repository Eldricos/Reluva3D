# The Ikusa engine

Ikusa is the engine of Ikusabune (戦船), a Japanese studio: five Windows
libraries, `IksBase`, `IksApp`, `Iks2DGrp`, `Iks3DGrp` and `IksSnd`, which a
game's own program is built on. Reluva is to run that program in its x86
emulator. Engine id `ikusa`, in `src/engines/ikusa/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Galaxy Angel](games/galaxyangel/README.md) | `galaxyangel` | Broccoli, 2002 | Windows | Japanese 1.00 | Not playable; recognised and imported from its CDs, its files partly worked out |

It has two sequels for Windows, Moonlit Lovers (2003) and Eternal Lovers
(2004) *(published)*. Whether they are on the same libraries hasn't been
checked.

## Where it stands

It recognises Galaxy Angel, imports it from its four CDs and checks its
files, but doesn't run it yet. That's Reluva's first game that isn't in a
Western language, and what it needs for that is shared code: Japanese text
in the emulated PC, in the launcher, on CDs and in installers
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
| `metadata/` | The launcher's details of each game |
| `tools/` | `reluva-tool ikusa` commands (`reluva-tool help ikusa` lists them) |

## Tests

`reluva-tests ikusa` runs its unit tests and its engine test
(`tests/engines/ikusa/`). What they cover, and what to check by hand:
[Galaxy Angel's TESTING.md](games/galaxyangel/TESTING.md).
