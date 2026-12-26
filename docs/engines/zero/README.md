# The Zero engine

Zero is the modding community's name for Pandemic Studios' engine for its
Star Wars Battlefront games *(published)*. Reluva reimplements it
natively, for a family of games; each game's pages are in `games/`.
Engine id `zero`, in `src/engines/zero/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Star Wars Battlefront](games/swbf/README.md) | `swbf` | LucasArts, 2004 | Windows | English 1.0 | The single-player game can be played: Instant Action, both campaigns and Galactic Conquest; and multiplayer between copies of Reluva |

Star Wars Battlefront II (2005) is said to use the engine too
*(published)*. No copy has been checked.

## Where it stands

It recognises Star Wars Battlefront, imports it from its three CDs and
checks its files. The data viewer shows its pictures, texts, models,
animations and maps, and puts soldiers on a map to fight. Started, it runs
the game's menus and missions by their own scripts, and every map can be
fought to its end, alone or with others. The plan is in [games/swbf/PLAN.md](games/swbf/PLAN.md).

## Using it

Adding or importing a game: see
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
| `zero.cpp` | The `MetaEngine` (what the launcher asks) and the `Engine` |
| `swbf/` | Star Wars Battlefront: recognising, importing and checking it, its files' sizes and MD5s; its scripts' functions (`shell*`), profiles, loading screen, what sounds in a map, and a battle as it's played |
| `metadata/` | What the launcher says of each game |
| `formats/` | The `ucfb` container, what's in it, and a catalog of it all |
| `battle/` | Soldiers, their weapons and shots, what stops them, and where they're seen from; no drawing or sound |
| `script/` | Runs the game's Lua scripts |
| `interface/` | The menus' objects and screens, and drawing them |
| `net/` | Sessions of people on different machines, and the battle they share |
| `media/` | Sounds, music and films by the game's names for them, and a battle's sounds |
| `render/` | Textures and models uploaded and drawn, a whole map, and a battle on it |
| `pages/` | The data viewer's pages |
| `tools/` | `reluva-tool zero` commands (`reluva-tool help zero` lists them) |

## Tests

`reluva-tests zero` runs its unit tests and its engine test
(`tests/engines/zero/`). What they cover, and what to check by hand:
[Star Wars Battlefront's TESTING.md](games/swbf/TESTING.md).
