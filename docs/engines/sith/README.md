# The Sith engine

Engine id `sith`, in `src/engines/sith/`. It's meant for the family of
LucasArts games on the Sith engine, which share Jedi Knight's files (GOB
archives, text levels and models, COG scripts), starting with Jedi Knight:
Dark Forces II, then its expansion, Mysteries of the Sith.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Jedi Knight: Dark Forces II](games/jk/README.md) | `jk` | LucasArts, 1997 | Windows | US retail, two CDs, unpatched | Played: the retail program hosted, imported from its CDs |
| [Jedi Knight: Mysteries of the Sith](games/mots/README.md) | `mots` | LucasArts, 1998 | Windows | US retail, one CD | Played: the retail program hosted, imported from its CD or its image with Jedi Knight's CD 2 |

## Where it stands

Jedi Knight's install is recognised, or made from its CDs, and its CDs
are found; its archives and their pictures, materials, colormaps, fonts,
string tables, sounds, sound classes, episodes, models, animations, puppets, sprites, particle clouds and levels are read, and the cut
scenes decoded, all shown or played by the data viewer
(`reluva-viewer`). The game is played: its own `JK.EXE`, run in Reluva's x86
emulator, in Reluva's window, with its sound and the CDs' music. See the game's [README](games/jk/README.md) and
[PLAN.md](games/jk/PLAN.md).

Mysteries of the Sith is recognised, imported from its CD or its image
(with Jedi Knight's CD 2, which it asks for once), and played the same
way, its `JKM.EXE` in the emulator; its files and SMUSH cut scenes are
in the data viewer. See its [README](games/mots/README.md) and
[PLAN.md](games/mots/PLAN.md).

## Using it

Add a game's install in the launcher (*Add Game...*), or import it from
its CDs or their images (*Import Game...*), and play it from there. The
data viewer is `reluva-viewer`. Each game's README says where it looks
for the CDs ([Jedi Knight](games/jk/README.md#using-it), [Mysteries of
the Sith](games/mots/README.md#using-it), which needs Jedi Knight's CD 2
linked with *Add other disc...* as it's imported).

## This folder

| Page | What's in it |
|---|---|
| This page | The engine, its games |
| [games/jk/](games/jk/README.md) | Jedi Knight: its formats, plan, tests and how it was worked out |
| [games/mots/](games/mots/README.md) | Mysteries of the Sith: its release, how it differs, its plan |

What every game would share stays with Jedi Knight's pages until a second
game is found to share it (docs/DOCUMENTATION_STANDARD.md).

## Code

| Path | What |
|---|---|
| `sith.cpp` | The `MetaEngine` (detection, making an `Engine`) and the `Engine`: the game in the window |
| `host/` | The game's program (`JK.EXE`, `JKM.EXE`) run in the x86 emulator: the process and its devices (`game_process.cpp`), and the game's own thread, its frames and input (`player.cpp`) |
| `games.cpp` | The games, their programs and CDs, and their releases |
| `release_files.cpp` | Each release's files, for telling a game's own from a mod's in a captured install |
| `cut_scene.cpp` | A cut scene, Smacker (Jedi Knight's) or SMUSH (Mysteries of the Sith's) |
| `content.cpp` | A mod profile's folders over the install, patches to the programs, scripts, the packages' layout |
| `folders.cpp` | Telling the CDs apart, finding them for an install, and their cut scenes |
| `import.cpp` | Making an install from the CDs, copies of them or their images (*Import Game...*) |
| `game_files.cpp` | The install's archives, as one set |
| `formats/` | The games' files: `.gob`, `.cmp`, `.bm`, `.mat`, `.sft`, `.uni`, `.snd`, `episode.jk`, `.3do`, `.key`, `.pup`, `.spr`, `.par`, `.jkl` |
| `render/` | Drawing models and levels in software through a colormap, for the data viewer |
| `pages/` | The data viewer, in `reluva-viewer` only: pictures, materials, colormaps, levels, models, sprites, fonts, string tables, sounds, sound classes, episodes, cut scenes |
| `tools/` | `reluva-tool sith` commands (`reluva-tool help sith` lists them) |

## Tests

- `reluva-tests sith` runs its unit tests and its engine test
  (`tests/engines/sith/`).
- A game-files test, when it has one: see
  [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).
- What they cover, and what to check by hand: the game's
  [TESTING.md](games/jk/TESTING.md).

## Terms

- **Sith:** LucasArts' engine for Jedi Knight, as the source file names
  in `JK.EXE`'s error messages call it (`sithWorld.c`, `sithThing.c`).
- **GOB:** the games' archives (`.gob`), holding their data files.
