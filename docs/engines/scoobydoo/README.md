# The Scooby-Doo engine

The engine is for The Learning Company's Scooby-Doo point-and-click
mysteries for Windows. It's meant for a family of games, starting with
Jinx at the Sphinx. Its id is `scoobydoo`, in `src/engines/scoobydoo/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Scooby-Doo! Jinx at the Sphinx](games/jinx/README.md) | `jinx` | The Learning Company, 2001 | Windows | Not yet | Not yet recognised |
| Scooby-Doo! Phantom of the Knight | | The Learning Company | Windows | | Not yet recognised; whether it shares the engine isn't known |
| Scooby-Doo! Showdown in Ghost Town | | The Learning Company | Windows | | Not yet recognised; whether it shares the engine isn't known |

The three were sold together as *Scooby-Doo! Mystery Adventures*. Jinx at
the Sphinx's program (`Scooby.exe`) is built on ImageBuilder Software's
own framework, MMFW (see [Terms](#terms)). The other two games join this
engine if their files show the same framework. Otherwise each one goes to
an engine of its own.

## Where it stands

It's at the template stage: it recognises no game yet and shows an empty
screen. The plan is in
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
| `scoobydoo.cpp` | The `MetaEngine` (name, detection table, making an `Engine`) and the `Engine` |
| `tools/` | `reluva-tool scoobydoo` commands (`reluva-tool help scoobydoo` lists them) |

## Tests

- `reluva-tests scoobydoo` runs its unit tests and its engine test
  (`tests/engines/scoobydoo/`).
- A game-files test, when it has one: see
  [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).
- What they cover, and what to check by hand:
  [games/jinx/TESTING.md](games/jinx/TESTING.md).

## Terms

- **MMFW:** ImageBuilder Software's C++ framework for its multimedia
  titles. The name is the tag that starts each of the game's resource
  files ("MMFW Pictures"...), and the folder in the program's build path.
  What it stands for isn't known.
- **ImageBuilder (IBS):** ImageBuilder Software, the studio whose logo
  (`IBSlogo.avi`) opens Jinx at the Sphinx.
