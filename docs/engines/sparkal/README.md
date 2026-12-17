# The Sparkal engine

Maxis's 3D engine of 1996-97, meant for a family of games: Streets of
SimCity first, then SimCopter, whose engine it was made from. The plan
is to run each game's own program in Reluva's x86 interpreter, with
Windows and DirectX stood in for
([games/streets/PLAN.md](games/streets/PLAN.md)). Engine id `sparkal`,
in `src/engines/sparkal/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Streets of SimCity](games/streets/README.md) | `streets` | Maxis, 1997 | Windows | English 1.0 (`Streets.exe`, `geo/SIM3D1.MAX`); any other by those files' names, as an unknown release | Recognised and imported; its own program runs in the emulator and is played, its menus, driving and radio, in software or 3dfx, and network play; a data viewer of its cities, models, pictures, fonts, SCURK's tiles, and its scenarios and cars |
| SimCopter | | Maxis, 1996 | Windows | | Not yet recognised: after Streets of SimCity runs |

Streets of SimCity's readme calls its 3D engine "a derivative of the
SimCopter engine", and its program keeps class names from SimCopter
(`CopterSparkalPalette`, `CCopterVehicleAdaptor`). Both drive through
cities made in SimCity 2000. "Sparkal" is the name the program gives
its application and window classes (`CSparkalApp`, `CSparkalWindow`).

## Where it stands

Streets of SimCity is recognised and imported from its CD, and its own
program runs in the emulator and is played from the launcher: its
menus, careers, garage, car lot, a city of SimCity 2000's, and driving,
with its sound and its radio, drawn by its software renderer or by its
3dfx one on Reluva's Glide stand-in or its OpenGL one on Reluva's
OpenGL stand-in, and network games between copies
of Reluva. See
[games/streets/](games/streets/README.md#where-it-stands).

## Using it

Each game's page says how to add it and play it:
[Streets of SimCity](games/streets/README.md#using-it).

## This folder

| Page | What's in it |
|---|---|
| This page | The engine and its family of games |
| [games/](games/) | A folder per game: [Streets of SimCity](games/streets/README.md) |

A page goes in a game's folder when it was worked out from that game, and
moves up to this folder once another game is found to share it. So far
everything was read from Streets of SimCity.

## Code

| Path | What |
|---|---|
| `sparkal.cpp` | The `MetaEngine` (name, recognising and importing, making an `Engine`) and the `Engine` |
| `detection.cpp` | The releases it recognises, and finding and copying the game's parts for an import |
| `file_chooser.cpp` | Reluva's own box for the game's Open and Save dialogs |
| `formats/font.cpp` | The bitmap fonts: a `.DEF`'s keys and rectangles, and its bitmap |
| `formats/max.cpp` | The 3D models: the palette, each model's points and faces |
| `formats/miff.cpp` | Maxis's MIFF files: their tags and chunks |
| `formats/scenario.cpp` | The scenarios and cars: a scenario's checkpoints and events, a car's fields |
| `formats/sc2.cpp` | SimCity 2000's cities: their chunks unpacked, their tiles' grids and labels |
| `formats/textures.cpp` | Maxis's texture files: their pictures |
| `formats/tiles.cpp` | SCURK's tile set: its tiles unpacked, and WinSCURK's palette |
| `host/game_process.cpp` | The game's own program and Smacker's DLL in the x86 emulator: its drives, DirectX, and the stand-ins only it needs |
| `host/player.cpp` | The program on a thread of its own: its frames, the input passed on, its sound, its file dialogs |
| `pages/` | The data viewer (`reluva-viewer` only): `city_viewer.cpp`, the cities drawn from above; `model_viewer.cpp`, the models; `bitmap_viewer.cpp`, the pictures; `font_viewer.cpp`, the fonts; `mission_viewer.cpp`, the scenarios and cars; `tile_viewer.cpp`, SCURK's tiles |
| `tools/` | `reluva-tool sparkal` commands (`reluva-tool help sparkal` lists them) |

## Tests

- `reluva-tests sparkal` runs its unit tests and its engine test
  (`tests/engines/sparkal/`).
- `ctest -L gamedata`, with `RELUVA_STREETS` at an imported copy of the
  game, runs its game-files test
  ([docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests)).
- What they cover, and what to check by hand:
  [games/streets/TESTING.md](games/streets/TESTING.md).

## Terms

- **Sparkal:** the engine's own name for its application and windows,
  in the class names `Streets.exe` keeps.
- **SCURK:** the SimCity Urban Renewal Kit, Maxis's city editor; the
  Streets of SimCity CD has a copy (`WINSCURK.EXE`).
