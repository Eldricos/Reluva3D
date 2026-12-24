# The X-Wing engine

Engine id `xwing`. It's meant for the family of Totally Games' space
combat simulators for LucasArts, starting with the last of them, Star
Wars: X-Wing Alliance.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Star Wars: X-Wing Alliance](games/xwa/README.md) | `xwa` | LucasArts, 1999 | Windows | English 1.0, two CDs | Recognised and imported from its CDs; not played yet ([PLAN.md](games/xwa/PLAN.md)) |

## Where it stands

X-Wing Alliance's install is recognised, or made from its two CDs, and
its CDs are found. It can't be played yet: starting it says so. A
command runs its retail program in Reluva's x86 emulator, without a
window, as far as flying a mission
([games/xwa/systems/hosting.md](games/xwa/systems/hosting.md)).

## Using it

*Import Game...* makes an install from the CDs or their images
([games/xwa/README.md](games/xwa/README.md#using-it)).

## This folder

| Page | What's in it |
|---|---|
| This page | The engine, its games |
| [games/xwa/](games/xwa/README.md) | X-Wing Alliance: its release, its files, its plan |

What every game would share stays with X-Wing Alliance's pages until a
second game is found to share it (docs/DOCUMENTATION_STANDARD.md).

## Code

| Path | What |
|---|---|
| `xwing.cpp` | The `MetaEngine` and, until the game is played, an `Engine` that says it can't be |
| `detection.cpp` | The releases, telling the CDs apart, and finding them for an install |
| `import.cpp` | Making an install from the CDs, copies of them or their images |
| `host/` | The retail program in the x86 emulator |
| `metadata/` | The game's record for the launcher |
| `tools/` | `reluva-tool xwing` commands (`reluva-tool help xwing` lists them) |

## Tests

`reluva-tests xwing` runs its unit tests and its engine test
(`tests/engines/xwing/`). What they cover:
[games/xwa/TESTING.md](games/xwa/TESTING.md).
