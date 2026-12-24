# The X-Wing engine

Engine id `xwing`. It's meant for the family of Totally Games' space
combat simulators for LucasArts, starting with the last of them, Star
Wars: X-Wing Alliance.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Star Wars: X-Wing Alliance](games/xwa/README.md) | `xwa` | LucasArts, 1999 | Windows | English 1.0, two CDs | Its own program runs in the x86 emulator: the movies, the menus, the first campaign mission and skirmishes; no playthrough by a person yet ([PLAN.md](games/xwa/PLAN.md)) |

## Where it stands

X-Wing Alliance's install is recognised, or made from its two CDs, and
its CDs are found. It plays in Reluva's window by running its retail
program in the x86 emulator
([games/xwa/systems/hosting.md](games/xwa/systems/hosting.md)), with a
controller, the mouse or the arrow keys as its joystick
([games/xwa/systems/controls.md](games/xwa/systems/controls.md)). Its
menus, movies, first campaign mission and skirmishes were seen in
scripted runs; nobody has played it through. Its files are read, and
shown in the data viewer
([games/xwa/README.md](games/xwa/README.md#its-files)).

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
| `xwing.cpp` | The `MetaEngine`, and the `Engine`: the window, its input and the game's frames |
| `detection.cpp` | The releases, telling the CDs apart, and finding them for an install |
| `import.cpp` | Making an install from the CDs, copies of them or their images |
| `formats/`, `game_files.cpp` | What the game's files hold, and finding them |
| `pages/` | The data viewer's pages |
| `verify.cpp` | *Verify Game Files*: what the lists name, and that each file reads |
| `host/` | The retail program in the x86 emulator, its thread, its joystick, and its commands from the inputs set in the launcher |
| `metadata/` | The game's record for the launcher |
| `tools/` | `reluva-tool xwing` commands (`reluva-tool help xwing` lists them) |

## Tests

`reluva-tests xwing` runs its unit tests and its engine test
(`tests/engines/xwing/`). What they cover:
[games/xwa/TESTING.md](games/xwa/TESTING.md).
