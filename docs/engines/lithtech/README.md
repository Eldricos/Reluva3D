# The LithTech engine

LithTech is Monolith's 3D engine for Windows games. A game on it is the
engine's program with the game's own libraries and archives. Reluva is
meant to run the shipped programs in its
[x86 emulator](../../common/x86/README.md), and doesn't play one yet.
Engine id `lithtech`, in `src/engines/lithtech/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Mysterious Journey II](games/mj2/README.md) | `mj2` | The Adventure Company, 2003 | Windows | English 1.01 | Recognised only |

No other LithTech game has been looked at. A folder holding one isn't
recognised, though the files' names are partly the same.

## Where it stands

The engine recognises its game and shows its details. Started from the
launcher, it says it can't be played yet. A command of `reluva-tool` runs
the game's own program with scripted input, into every world
([running.md](games/mj2/systems/running.md)). What comes next is in
[the game's plan](games/mj2/PLAN.md).

## Using it

[Mysterious Journey II's page](games/mj2/README.md#using-it) says how to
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
| `lithtech.cpp` | The `MetaEngine` (name, details, making an `Engine`) and the `Engine` |
| `detection.cpp` | The releases it recognises |
| `host/` | `GameProcess`: the game's own program in the x86 emulator |
| `metadata/` | What the launcher says of each game |
| `tools/` | `reluva-tool lithtech` commands (`reluva-tool help lithtech` lists them) |

## Tests

`reluva-tests lithtech` runs its unit tests and its engine test
(`tests/engines/lithtech/`). What they cover, and what to check by hand:
[Mysterious Journey II's TESTING.md](games/mj2/TESTING.md).
