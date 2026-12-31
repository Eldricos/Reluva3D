# The Factor 5 engine

Engine id `factor5`. It's meant for the Windows games Factor 5 made with
LucasArts, starting with the first of them, Star Wars: Rogue Squadron 3D.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Star Wars: Rogue Squadron 3D](games/rogue/README.md) | `rogue` | LucasArts, 1998 | Windows | English 1.3, one CD | Partial: played as far as the first mission, by its own program ([PLAN.md](games/rogue/PLAN.md)) |

Star Wars: Episode I - Battle for Naboo is the natural next one: the same
studios, and a later game of the same kind. That it's the same engine
underneath is a guess until a copy has been looked at.

## Where it stands

Rogue Squadron 3D's install is recognised, or made from its CD, and its
files are verified. Its retail program is played in Reluva's x86 emulator
([games/rogue/systems/hosting.md](games/rogue/systems/hosting.md)), as far
as flying the first mission in scripted runs. Most of its files are read,
and shown in the data viewer. No playthrough by hand is
recorded.

## Using it

*Import Game...* makes an install from the CD or its image
([games/rogue/README.md](games/rogue/README.md#using-it)).

## This folder

| Page | What's in it |
|---|---|
| This page | The engine, its games |
| [games/rogue/](games/rogue/README.md) | Rogue Squadron 3D: its release, its files, its plan |

What every game would share stays with Rogue Squadron's pages until a
second game is found to share it (docs/DOCUMENTATION_STANDARD.md).

## Code

In `src/engines/factor5/`:

| Path | What |
|---|---|
| `factor5.cpp` | The `MetaEngine`, and the `Engine`: the window, the sound, pausing and leaving |
| `detection.cpp` | The releases, and finding the CD's files for an install |
| `import.cpp` | Making an install from the CD, a copy of it or its image |
| `verify.cpp` | Checking the data files are whole |
| `formats/` | Readers of the game's files: the two containers, and each kind of file in them |
| `game_files.cpp` | A game's archives opened together, and each file's kind |
| `pages/` | The data viewer |
| `picture.cpp` | The frames in the window, their 3D on the graphics card, and widescreen's menus |
| `host/` | The retail program in the x86 emulator (`game_process.cpp`), on a thread of its own (`player.cpp`), its menus' pointer (`menu_pointer.cpp`), and what's changed in it to fly wide (`widescreen.cpp`) |
| `metadata/` | The game's record for the launcher |
| `tools/` | `reluva-tool factor5` commands (`reluva-tool help factor5` lists them) |

## Tests

`reluva-tests factor5` runs its unit tests and its engine test
(`tests/engines/factor5/`). What they cover:
[games/rogue/TESTING.md](games/rogue/TESTING.md).
