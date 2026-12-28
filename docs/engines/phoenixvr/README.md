# The Phoenix VR engine

Phoenix VR is 4X Technologies' engine for first-person adventures seen
from fixed points, each a still picture or a 360° panorama the player
looks around, driven by scripts in plain text. Reluva reimplements it
natively, for a family of games; each game's pages are in `games/`.
Engine id `phoenixvr`, in `src/engines/phoenixvr/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Sherlock Holmes: The Mystery of the Mummy](games/shmummy/README.md) | `shmummy` | Frogwares, DreamCatcher, 2002 | Windows | English | Playable from a new game to the credits |

The same middleware is said to run other games of its time (Amerzone, The
Messenger, Necronomicon, the Dracula games, The Omega Stone); each would
get a folder in `games/` once a copy has been checked *(published)*.

## Where it stands

The Mystery of the Mummy's English release is recognised and imported,
and plays from its logos and a new game to the credits, its five levels
with their puzzles, inventory, movies, sound, saving and loading
([games/shmummy/README.md](games/shmummy/README.md)). The plan is in
[games/shmummy/PLAN.md](games/shmummy/PLAN.md).

## Using it

Each game's page says how to add it and play it:
[The Mystery of the Mummy](games/shmummy/README.md#using-it).

## This folder

| Page | What's in it |
|---|---|
| This page | The engine and its family of games |
| [games/](games/) | A folder per game, for what was worked out from it: [shmummy](games/shmummy/README.md) |

A page goes in a game's folder when it was worked out from that game, and
moves up to this folder once another game is found to share it.

## Code

| Path | What |
|---|---|
| `phoenixvr.cpp` | The `MetaEngine` and the `Engine` |
| `detection.cpp`, `detection.h` | The detection table, and importing a game from its CD |
| `formats/` | Reading the games' files: scripts, hot spots, pictures, text lists; saved games, read and written |
| `game/` | Playing: the scripts run (`interpreter`), a level played (`game`), looking round (`look`), the pointers, the sprites, the messages, the sounds, the inventory and its panels, the movies, the notebook, saving and loading, the puzzles, the gauge and the timers, the special items (`items`), level 5's picture grid (`griddlers`) |
| `render/` | Drawing a panorama |
| `tools/` | `reluva-tool phoenixvr` commands (`reluva-tool help phoenixvr` lists them) |

## Tests

- `reluva-tests phoenixvr` runs its unit tests and its engine test
  (`tests/engines/phoenixvr/`).
- A game-files test, with your own copy of the game: `RELUVA_SHMUMMY=<its
  folder> ctest -L gamedata -R phoenixvr`
  ([TESTING.md](games/shmummy/TESTING.md#the-game-files-test),
  [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests)).
- What they cover, and what to check by hand:
  [The Mystery of the Mummy's TESTING.md](games/shmummy/TESTING.md).

## Terms

- **Warp:** one place the player stands, a panorama or a still picture
  (`.vr`) with its hot spots (`.tst`).
- **Test:** a hot spot of a warp, numbered from 0, and the script block
  run for it.
