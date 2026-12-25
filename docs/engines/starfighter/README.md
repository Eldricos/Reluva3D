# The Star Wars: Starfighter engine

Runs Star Wars: Starfighter, LucasArts' space and air combat game, by
hosting its retail program. The first mission has been flown for a short
while; nobody has played a mission to its end yet.
Engine id `starfighter`, a single-game engine.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Star Wars: Starfighter | `starfighter` | LucasArts, 2002 | Windows | English (US) 1.0; others as an unknown release | Starts, saves and flies; not played through |

The program calls its engine Europa, and its files name the studio
Secret Level for the Windows version. Its sequel, Jedi Starfighter,
came out on consoles only, so no second game is planned
([PLAN.md](PLAN.md#decisions)).

## Where it stands

The retail program runs in the x86 emulator, in Reluva's window: its
movies, menus and saves, and the first mission's start, flown with
keyboard, mouse or controller
([systems/running.md](systems/running.md)). Its 3D is drawn on the GPU, or
on the processor. Three later missions were gone to by a console command,
and drew. Not seen yet: a mission won, the speed on a graphics card, and
whether the sound is right to the ear. [PLAN.md](PLAN.md#phases) has the
phases from here.

### The install and the CD

One CD, `SFTR_CD1`, mastered in January 2002; its image is one track of
MODE2/2352. An InstallShield 6 cabinet (`data1.hdr`) holds the game, but
`EUROPA.EXE` lies loose on the disc, and is the installed one byte for
byte.

| File | What it is |
|---|---|
| `Game/Europa.exe` | The game, 1,376,256 bytes, MD5 `29ee434af169cfce1026a765c8f30a4b` |
| `Game/LEC*.dll` | The engine's libraries: objects, resources, 3D, missions, AI, renderers, sound, input |
| `Game/resource.pak`, `common.pak`, `english.pak` | Models, pictures, scripts, missions, text ([formats/pak.md](formats/pak.md)) |
| `Game/Streams/` | Music and cut scene sound (WAV), dialogue (MP3), movies (Bink) |
| `Starfighter.exe`, `Mapper.exe` | The launcher and the controller setup, neither needed to run the game |

No CD check or protection was found in the program's strings and sections,
and the trial ran with no CD, so there seems to be none *(inferred)*.
More is in [research/first-survey.md](research/first-survey.md).

## Using it

*Import Game...* takes the CD, a copy of it, an image of it (a cue sheet or
an `.iso`), or an install, or a folder holding one of these. An install can
also be added as it is: the folder with `Game` in it.

Settings has the size the game draws at, widescreen and smoothing
([systems/graphics.md](systems/graphics.md#in-reluva)), who draws its 3D, and
whether it's given the controller. *Game Controls* has its 20 controls
([systems/controls.md](systems/controls.md)).

```bash
reluva-tool import <CD, image or folder> <destination>
reluva-tool starfighter verify <game folder>
reluva-tool starfighter pak <packfile>...
reluva-tool starfighter read <game folder>
reluva-tool starfighter page <game folder> <page> <out.png>
reluva-tool starfighter host <game folder> -seconds 30 -shots <folder>
reluva-tool starfighter play <game folder> <folder for its saves>
```

### In the launcher

The [checklist](../../launcher-integration.md#checklist) is done, but for
these, left out because:

| Item | Why |
|---|---|
| Continue Game | The game loads its saves from its own menu, and no way to start in one is known |
| Frame rate | It goes as fast as it's drawn, up to 60 shown a second ([systems/graphics.md](systems/graphics.md#time)); a slower one isn't offered |
| Discs needed, missing content | The installer copies everything; it runs without the CD |
| Patches and expansions | None was found in a web search, December 2026. The import takes the CD or an install |
| Players and driving devices | One player, and no driving |

### The data viewer

`reluva-viewer <game folder>` shows what the game's files hold. Tab goes to
the next page and Esc leaves; Up, Down, Page Up, Page Down, Home and End go
through a page's list, and typing goes to a name.

| Page | What it shows | Its keys |
|---|---|---|
| Models | Each model, with its animation | Left, Right, `[` and `]` turn it, `+` and `-` go nearer and farther, Space plays or stops, Enter is the next level of detail |
| Pictures | Each picture | Space shows its clear parts too |
| Fonts | Each font's letters | |
| Sounds | Effects, music and speech, with the words said | Space plays or stops |
| Movies | Each movie | Space plays or stops, Right goes on a second |
| Missions | Each mission from above | Enter lists its objects, Left and Right go through the list, `+` and `-` go nearer and farther |
| Classes | Each kind of object and weapon | Left and Right go through a long one |
| Texts | Every text file | The same |

`reluva-tool starfighter page` draws one as a picture, after given keys and
times.

## This folder

| Page | What's in it |
|---|---|
| This page | The game, where the engine stands |
| [PLAN.md](PLAN.md) | How the game will be brought to Reluva, and the trial behind the choice |
| [systems/game-files.md](systems/game-files.md) | The CD's and the install's files, telling releases apart, importing |
| [systems/running.md](systems/running.md) | How the retail program is run, its registry, how far it gets |
| [systems/graphics.md](systems/graphics.md) | The picture's size, widescreen, smoothing, and the game's use of time |
| [systems/controls.md](systems/controls.md) | Its keys, mouse and controller, and changing them |
| [formats/pak.md](formats/pak.md) | The packfiles, and what's in them |
| [formats/mdl.md](formats/mdl.md), [msh.md](formats/msh.md), [mtl.md](formats/mtl.md), [ani.md](formats/ani.md) | Models: their parts, meshes, materials and animations |
| [formats/c3po.md](formats/c3po.md) | The kinds of object and weapon |
| [formats/wrl.md](formats/wrl.md) | Missions and computer pilots |
| [formats/text.md](formats/text.md) | Settings, catalogs and fonts |
| [research/](research/README.md) | Working notes: the first survey |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

In `src/engines/starfighter/`:

| File | What's in it |
|---|---|
| `starfighter.cpp` | The engine as the launcher sees it |
| `detection.cpp` | Recognising, importing and verifying the game |
| `release_files.cpp` | The English 1.0 release's files, with sizes and MD5s |
| `formats/packfile.cpp` | The packfiles |
| `formats/mesh.cpp`, `formats/model.cpp`, `formats/animation.cpp`, `formats/geometry.cpp` | Readers of what a model is made of |
| `formats/class_file.cpp`, `formats/block_text.cpp`, `formats/tables.cpp` | Readers of classes, missions and texts |
| `game/game_data.cpp`, `game/model_set.cpp` | The game's files by name; a model put together |
| `pages/` | The data viewer |
| `host/player.cpp` | The program on a thread of its own, its input and frames |
| `host/controls.cpp`, `host/control_maps.cpp` | The player's controls, and telling flight from menus |
| `host/picture.cpp` | The picture's size, shape and smoothing |
| `host/game_process.cpp`, `host/registry.cpp` | The retail program in the x86 emulator |
| `src/engines/starfighter/tools/files.cpp`, `src/engines/starfighter/tools/data.cpp`, `src/engines/starfighter/tools/host.cpp`, `src/engines/starfighter/tools/play.cpp` | The `reluva-tool` commands |

## Tests

Unit tests, an engine test and a game-files test: [TESTING.md](TESTING.md).

## Terms

- **Class library:** a DLL the engine loads by name from the registry, as
  a renderer or a sound driver, instead of importing it.
- **Packfile:** an archive of the game's, `.pak` or `.pmdl`
  ([formats/pak.md](formats/pak.md)).
