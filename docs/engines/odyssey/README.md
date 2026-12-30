# The Odyssey engine

Odyssey is BioWare's engine for Knights of the Old Republic, rewritten
from the Aurora engine of Neverwinter Nights (Wikipedia) *(published)*.
Reluva reimplements it natively, for a family of games; each game's pages
are in `games/`. Engine id `odyssey`, in `src/engines/odyssey/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Star Wars: Knights of the Old Republic](games/kotor/README.md) | `kotor` | BioWare, LucasArts, 2003 | Windows | US 1.0; others as unknown releases | Recognised and imported from its CDs' files, not played yet; its archives, tables, strings, GFF structures, textures, models, walkmeshes, areas, sounds and films read, and shown in the data viewer |

Knights of the Old Republic II (Obsidian, 2004) is on the same engine
(Wikipedia), and Jade Empire (BioWare, 2005) on a changed form of it
(Gamepressure; SteamDB says Aurora) *(published)*. No copy of either
has been checked.

## Where it stands

It reads Knights of the Old Republic's archives, tables, strings and GFF
structures, its textures, models, walkmeshes, layouts, sounds and films,
and finds a resource in the order the game's program does; each is
checked over every file of the US 1.0 install. It recognises the game,
imports it from its CDs' files and verifies them, but shows an empty
screen. Its data viewer shows the files, every area among them. The
plan is in [games/kotor/PLAN.md](games/kotor/PLAN.md).

## Using it

The game can be added and imported, but not played: see
[Knights of the Old Republic's page](games/kotor/README.md#using-it).

`reluva-viewer` shows a game's files on nine pages; Tab moves to the
next, Esc leaves:

| Page | What it shows | Keys |
|---|---|---|
| Containers | Where the game finds its resources, in the order it asks | |
| Textures | Every TPC and TGA | Left/Right step, PageUp/PageDown jump 100, Home/End; L the next layer (a cube map's face, a sheet's frame), M the next level, X the TXI |
| Fonts | The fonts, drawn from their glyph tables | Left/Right step; P the texture with each glyph's box |
| Models | Every model in 3D, with its animations and its supermodels' | Left/Right step, PageUp/PageDown jump 100; drag to turn, wheel or +/- to zoom, R to reset; C and V the animation, Space pauses; T textures, L lightmaps, W the walkmesh's mesh, H the meshes the game hides, M reflections (mixed by one minus the texture's alpha, added by it, added by the alpha, off), I the info |
| Walkmeshes | Every WOK, PWK and DWK, its faces coloured by material | Left/Right step; drag to turn, wheel to zoom |
| Areas | Each module's area: its rooms with their lightmaps, its doors, placeables and creatures | Left/Right the module; drag to look, W/A/S/D/Q/E to move (Shift faster), R back to where the player comes in, B from above; O the objects, K the walkmeshes, V only the rooms the camera's room sees, M reflections as for models, F the fog, G the grass, H the shadows |
| Text | GFF files, tables, the string table, dialogues, layouts and the like | Left/Right a file, F the next kind; Up/Down, PageUp/PageDown and Home/End scroll; D a dialogue's tree or its GFF |
| Sounds | Every sound, in the archives and the stream folders | Left/Right step, PageUp/PageDown jump 100, F the next folder; Space or Enter plays or stops |
| Films | The films in `movies/`, with their sound | Left/Right a film, Space pauses, Enter starts it again |

The 3D pages need Vulkan or Metal; without them they say so.

## This folder

| Page | What's in it |
|---|---|
| This page | The engine and its games |
| [games/](games/) | A folder per game, for what was worked out from it: [kotor](games/kotor/README.md) |

A page goes in a game's folder when it was worked out from that game, and
moves up to this folder once another game is found to share it.

## Code

| Path | What |
|---|---|
| `odyssey.cpp` | The `MetaEngine` (name, detection, import, the launcher's hooks, making an `Engine`) and the `Engine` |
| `metadata/` | Each game's details for the launcher (`kotor.ini`) |
| `formats/` | The family's formats, each read by a class of its own: the resource types (`resource_type.*`), the key and its BIFs (`key.*`), ERF (`erf_archive.*`) and RIM (`rim_archive.*`) archives on the base they share (`resource_archive.*`), GFF (`gff.*`), 2DA (`two_da.*`), the string table (`talk_table.*`), textures (`tpc.*`) and their settings (`txi.*`), models (`mdl.*`), walkmeshes (`bwm.*`), layouts (`lyt.*`), visibility (`vis.*`), menu layouts (`gui.*`), the sounds' wrappings (`sound.*`), and the formats as text (`text.*`) |
| `kotor/` | Knights of the Old Republic's own code: its releases and Verify Game Files (`detection.*`), its import from the CDs (`import.*`), its order of search (`resources.*`), its aliases (`aliases.*`), its ini read as its program reads it (`game_ini.*`), its controls and their keys in the ini (`controls.*`), its options as the ini keeps them (`options.*`), and a folder as it lists one (`game_folder.*`) |
| `script/` | The script machine, which runs compiled scripts and holds their actions (`machine.*`) |
| `render/` | Models and their textures in 3D, posed, lit and drawn, for the data viewer's 3D pages and the game (`scene.*`); a module's area (`area.*`), and the area drawn from an eye (`area_view.*`) |
| `game/` | The game running: the logos' films (`film.*`), the main menu (`main_menu.*`), character creation (`chargen_menu.*`), the loading screen (`loading_screen.*`), a module played with its camera (`area_play.*`) and its area's sounds (`area_sounds.*`) and party selection screen (`party_screen.*`), the main interface over it (`main_interface.*`) with the area's map (`area_map.*`), a container's screen (`container_screen.*`) and the item lists it shares (`item_list.*`), the in-game menus with their map, inventory and equipment (`ingame_menu.*`) and the slots worn in (`equipment.*`), the tutorial windows in play (`tutorial_windows.*`), the path points runs are planned by (`paths.*`), the Options menu (`options_menu.*`) and its Key Mapping screen (`key_mapping.*`), and the run from one to the other (`game.*`) |
| `gui/` | The menus drawn on the CPU from their layouts, with the game's pictures and fonts, and where a panel goes in a window (`painter.*`) |
| `world/` | A module's objects as its files place them, with their scripts (`objects.*`); the routines scripts call on them, and a module's start (`world.*`, `routines.cpp`); which modules are kept (`module_save.*`) |
| `pages/` | The data viewer, `reluva-viewer`'s: its 2D pages (`viewers.*`), what the 3D pages share (`page3d.h`), the model and walkmesh pages (`model_page.cpp`), the area page (`area_page.cpp`), the menus page (`gui_page.cpp`), and the viewer itself (`viewer.cpp`) |
| `tools/` | `reluva-tool odyssey` commands (`reluva-tool help odyssey` lists them); `checks.*` holds what they share |

## Tests

`reluva-tests odyssey` runs its unit tests and its engine test
(`tests/engines/odyssey/`); with the game's install in `RELUVA_KOTOR`,
ctest runs the game-files test too
(`tests/engines/odyssey/gamedata.cmake`). What they cover, and what to
check by hand: [Knights of the Old Republic's
TESTING.md](games/kotor/TESTING.md).
