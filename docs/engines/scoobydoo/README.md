# The Scooby-Doo engine

The engine is for The Learning Company's Scooby-Doo point-and-click
mysteries for Windows. It's meant for a family of games, starting with
Jinx at the Sphinx. Its id is `scoobydoo`, in `src/engines/scoobydoo/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Scooby-Doo! Jinx at the Sphinx](games/jinx/README.md) | `jinx` | The Learning Company, 2001 | Windows | English (by `Scooby.exe` and `Mummy.mms`); others by file names, as "unknown release" | Recognised and imported; playable to the end at each of its three levels |
| Scooby-Doo! Phantom of the Knight | | The Learning Company | Windows | | Not yet recognised; whether it shares the engine isn't known |
| Scooby-Doo! Showdown in Ghost Town | | The Learning Company | Windows | | Not yet recognised; whether it shares the engine isn't known |

The three were sold together as *Scooby-Doo! Mystery Adventures*. Jinx at
the Sphinx's program (`Scooby.exe`) is built on ImageBuilder Software's
own framework, MMFW (see [Terms](#terms)). The other two games join this
engine if their files show the same framework. Otherwise each one goes to
an engine of its own. Until one joins, the engine says it runs one game,
so the launcher's Settings offers no *All Scooby-Doo Games*.

## Where it stands

Jinx at the Sphinx is recognised, imported and playable: its own
program runs in the x86 interpreter, from the logos to the credits, at
each of its three levels. Mods are read over its drives, and a
translation pack's subtitles drawn over its spoken lines
([mods](games/jinx/systems/content.md),
[translations](games/jinx/systems/translation.md)). Left of the plan are a person listening to
its sound and a few of its saves' flags; see [games/jinx/](games/jinx/README.md#where-it-stands). The plan is in
[games/jinx/PLAN.md](games/jinx/PLAN.md).

## Using it

Each game's page says how to add it and play it:
[Jinx at the Sphinx](games/jinx/README.md#using-it).

## This folder

| Page | What's in it |
|---|---|
| This page | The engine and its family of games |
| [games/](games/) | A folder per game: [Jinx at the Sphinx](games/jinx/README.md) |

Every page is in the folder of the game it was worked out from. It moves
up to this folder once another game is found to share it. So far
everything comes from Jinx at the Sphinx.

## Code

| Path | What |
|---|---|
| `scoobydoo.cpp` | The `MetaEngine` (name, recognising and importing, making an `Engine`) and the `Engine` |
| `detection.cpp` | The detection table, and importing from a CD, its image or an install |
| `formats/` | The game's files: `mmfw.cpp`, the resource files' header and tables; the pictures, sounds, films and scripts each in a file of their own |
| `game/` | The game's own rules: animations and scenes played (`animation_player.cpp`, `scene_player.cpp`), the board, the diary, the map and the puzzles (`screens.cpp`), and `game_data.cpp`, a game folder's files opened together |
| `pages/` | The data viewer's pages (in `reluva-viewer`) |
| `host/` | `game_process.cpp`: the game's own program, run in the x86 interpreter; `player.cpp`: it played on a thread of its own, its windows' pictures put together and input passed on ([running.md](games/jinx/systems/running.md)); `speech.cpp`: a pack's subtitles started as the program starts a spoken sound |
| `content.cpp`, `release_files.cpp` | Mods on the program's drives, patches to it, and the release's files ([content.md](games/jinx/systems/content.md)) |
| `translation.cpp` | The spoken sounds a pack gives subtitles for ([translation.md](games/jinx/systems/translation.md)) |
| `tools/` | `reluva-tool scoobydoo` commands (`reluva-tool help scoobydoo` lists them) |

## Tests

- `reluva-tests scoobydoo` runs its unit tests and its engine test
  (`tests/engines/scoobydoo/`).
- Its game-files test, with your own copy of the game
  (`RELUVA_JINX`, ctest `scoobydoo.gamedata.<step>`): see
  [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).
- What they cover, and what to check by hand:
  [games/jinx/TESTING.md](games/jinx/TESTING.md).

## Terms

- **MMFW:** ImageBuilder Software's C++ framework for its multimedia
  titles. The name is the tag that starts each of the game's resource
  files ("MMFW Pictures"...), and the folder in the program's build path.
  What it stands for isn't known.
- **Resource file:** one of MMFW's files of pictures, sounds, films or
  scripts ([mmfw.md](games/jinx/formats/mmfw.md)).
- **ImageBuilder (IBS):** ImageBuilder Software, the studio whose logo
  (`IBSlogo.avi`) opens Jinx at the Sphinx.
