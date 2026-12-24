# The Zero engine

Zero is the modding community's name for Pandemic Studios' engine for its
Star Wars Battlefront games *(published)*. Reluva reimplements it
natively, for a family of games; each game's pages are in `games/`.
Engine id `zero`, in `src/engines/zero/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Star Wars Battlefront](games/swbf/README.md) | `swbf` | LucasArts, 2004 | Windows | None yet | Not yet recognised; its files surveyed |

Star Wars Battlefront II (2005) is said to use the engine too
*(published)*. No copy has been checked.

## Where it stands

Started from the template: it recognises nothing yet, and shows an empty
screen. Its files' container can be read. The plan is in [games/swbf/PLAN.md](games/swbf/PLAN.md).

## Using it

Nothing to use yet: see
[Star Wars Battlefront's page](games/swbf/README.md#using-it).

## This folder

| Page | What's in it |
|---|---|
| This page | The engine and its games |
| [games/](games/) | A folder per game, for what was worked out from it: [swbf](games/swbf/README.md) |

A page goes in a game's folder when it was worked out from that game, and
moves up to this folder once another game is found to share it.

## Code

| Path | What |
|---|---|
| `zero.cpp` | The `MetaEngine` (name, detection table, making an `Engine`) and the `Engine` |
| `formats/` | The `ucfb` container and its hashes, and the classes' property names |
| `tools/` | `reluva-tool zero` commands (`reluva-tool help zero` lists them) |

## Tests

`reluva-tests zero` runs its unit tests and its engine test
(`tests/engines/zero/`). What they cover, and what to check by hand:
[Star Wars Battlefront's TESTING.md](games/swbf/TESTING.md).
