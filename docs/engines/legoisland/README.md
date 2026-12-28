# The LEGO Island engine

LEGO Island (Mindscape, 1997), an open-world adventure on a LEGO island
for young players: an engine for this one game. Its code is almost all in
`LEGO1.DLL`, the "LegoOmni Library", which is to be run in Reluva's x86
interpreter with Windows and DirectX stood in for ([PLAN.md](PLAN.md)).
Engine id `legoisland`, in `src/engines/legoisland/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| LEGO Island | `legoisland` | Mindscape / LEGO Media, 1997 | Windows | English 1.0 (`LEGO1.DLL`, `WORLD.WDB`); any other by its files' names, as an unknown release | Playable: its intro through Acts 1, 2 and 3, its builds and saving ([TESTING.md](TESTING.md)) |

## Where it stands

It recognises the English 1.0 release, and other releases by their
files' names, and imports the game from its CD into one folder
([systems/game-files.md](systems/game-files.md)). It reads the SI
archives, and gives back their pictures, sounds and animations as the
files they were made from ([formats/si.md](formats/si.md)), which the
data viewer shows and plays, and the world database's models, parts and
textures ([formats/wdb.md](formats/wdb.md)), which it draws in 3D, the
worlds' lists of animations ([formats/dta.md](formats/dta.md)), and the
SI files' animations, models, textures and paths
([formats/obj.md](formats/obj.md)), whose models it draws and
animations it plays in 3D, and their events
([formats/si.md](formats/si.md#evt-an-event)).

**The game plays**, its own code run in the x86 interpreter
([systems/running.md](systems/running.md)): it loads its world, plays its
intro (a click skips it) with its sound, and opens the Information
Center, its 3D drawn: the Infomaniac walks and talks, and its rooms
answer clicks, on their 2D controls and on 3D objects. A player
registered and a character dragged to a place on the map, it goes out
to the island, drawn in 3D, on the GPU or the processor: the arrow keys
walk around it, every vehicle is driven, and the four builds are built,
painted and ridden. Acts 2 and 3 play to their end, and the game saves
and loads as the original. How far each part has been played, and what
is still to try (the races to their end), is in [TESTING.md](TESTING.md);
what isn't supported is in [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#not-supported).
The plan is in [PLAN.md](PLAN.md).

## Using it

*Import Game...* in the launcher, with the CD (or a copy of it), copies
everything the game needs, 520 MB, into a folder of its own; started from
an install folder, *Add CD or Installed Game...* adds the CD. *Add
Game...* takes a folder with the CD's scripts (the CD, or an import); an
install alone it doesn't add, as the game plays its worlds from the CD,
and asks for the CD instead (*Discs Needed*), which it then imports with
the install.

**Playing:** start it from the launcher. The mouse and keyboard are the
game's, and a joystick too with *Use a Joystick*; a click skips the
intro. The window losing focus pauses it, its sound and clock with it. Closing the window asks first, as what
the game hasn't saved would be lost. Its saved games (`History.gsi`,
`Players.gsi`) go to the game's own folder in Reluva's
(`games/<name>/`).

**Mods** play through a mod profile, their folders read over the game's
([content system, P7.8b](../../common/content-system.md)), laid out as
an import is: `lego/data/WORLD.WDB`, `lego/Scripts/ISLE.SI`. A mod gives
a whole `.si`, whose objects' data is interleaved by play time. Its
programs or DLLs are never run, but a mod may patch `ISLE.EXE` and
`LEGO1.DLL`, and have a script, once agreed to. A profile keeps its own
saved games, a new one starting with none.

**The data viewer:** `reluva-viewer` with the game; Tab goes from page to
page.

- **SI files:** their objects, as a tree, and the selected one's
  details; a still is drawn, and a sound, FLC or Smacker animation
  played. Up/Down pick an object (PageUp/PageDown by 20, Home/End),
  Left/Right the SI file, M shows media only or every object, Space
  plays or stops, A plays each as it's picked. A 3D object's contents
  are said in a line, and a texture drawn.
- **`WORLD.WDB`'s textures:** each drawn as large as fits, with its
  palette. Up/Down pick one (PageUp/PageDown by 20, Home/End).
- **`WORLD.WDB`'s models and parts,** in 3D (it needs a GPU with Vulkan
  or Metal): Up/Down pick one (PageUp/PageDown by 20, Home/End), L a
  less detailed LOD, drag to turn, the wheel or +/- to come nearer, R
  to reset the view, I to hide the details.
- **The SI files' models and animations,** in 3D: Left/Right pick the
  SI file, Up/Down the model or animation (PageUp/PageDown, Home/End);
  an animation plays round and round, Space pauses it, and C looks
  through its camera, if it moves one. L, R, I, the mouse and +/- as on
  the page before.
- **The worlds' animation lists** (`*INF.DTA`): Left/Right pick the
  world, Up/Down the animation (PageUp/PageDown, Home/End); its fields
  and models, and a map from above of where each animation plays.

**In the launcher:** its details, icon (from `ISLE.EXE`), window title,
its readme (`README.HLP`) under *Manual and Documents*, and Verify Game
Files, which reads the world database and the CD's scripts, and for 1.0
asks for all 26 of them. Continue Game, manual pause and the shared
frame cap aren't offered yet,
each with its reason in the details panel
([gameplay-integration.md](../../gameplay-integration.md#lego-island-and-ultimate-yahtzee-in-the-launcher)).

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The plan, its phases and the decisions taken |
| [formats/](formats/) | A page per file format: [si.md](formats/si.md) (the SI archives), [wdb.md](formats/wdb.md) (the world database), [dta.md](formats/dta.md) (the worlds' animation lists), [obj.md](formats/obj.md) (the SI files' 3D objects), [characters.md](formats/characters.md) (the characters' looks, in `LEGO1.DLL`) |
| [systems/](systems/) | How the game behaves: [game-files.md](systems/game-files.md) (its files, and telling releases apart), [running.md](systems/running.md) (its own code in the x86 interpreter) |
| `research/` | Working notes: address maps, raw findings, notes on recordings |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `legoisland.cpp` | The `MetaEngine` (name, making an `Engine`, importing) and the `Engine` |
| `content.cpp` | Mod profiles: the layers, patches, scripts' limits, the layout, the start under one |
| `detection.cpp` | The releases it recognises, and finding and copying the game's parts for an import |
| `formats/dta.cpp` | The worlds' `*INF.DTA` files: their animations and the models each uses |
| `formats/gph.cpp` | The SI files' paths: the ground characters and vehicles move on |
| `formats/si.cpp` | The SI archives: their objects, their chunks, and their media as standard files |
| `host/game_process.cpp` | `ISLE.EXE` and `LEGO1.DLL` loaded and run in the x86 interpreter, and the files they find, a mod profile's over the game's |
| `formats/wdb.cpp` | The world database: its worlds, parts, models and textures; and the SI files' animations, models and textures, laid out as its |
| `pages/` | The data viewer (`reluva-viewer` only): `si_viewer.cpp`, the SI files' page; `wdb_viewer.cpp`, the world database's textures and models; `si_scene_viewer.cpp`, the SI files' models and animations; `scene.cpp`, drawing and placing models for both; `dta_viewer.cpp`, the worlds' animation lists |
| `tools/` | `reluva-tool legoisland` commands (`reluva-tool help legoisland` lists them) |

## Tests

- `reluva-tests legoisland` runs its unit tests and its engine test
  (`tests/engines/legoisland/`).
- A game-files test, when it has one: see
  [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Omni:** Mindscape's engine under the game; `LEGO1.DLL` names its
  classes `Mx...` (the engine) and `Lego...` (the game).
- **SI (Interleaf):** the archives on the CD holding the game's scripts
  and the media they play, laid out to be streamed from the CD.
- **Presenter:** the class an SI object names to play it (a sound, an
  animation, a model).
- **Object, chunk, piece:** an SI file's `MxOb` records, the `MxCh`
  chunks of their data, and the pieces (a header, a frame, a second of
  sound) the chunks join into ([formats/si.md](formats/si.md)).
- **World:** a part of the game with its own models (`ACT1`, the
  island in Act 1; `HOSP`, the hospital), as `WORLD.WDB` lists them.
- **Model, part, ROI, LOD:** a thing in a world; a piece models share
  (a steering wheel, a hat); an ROI ("real-time object instance"), one
  thing drawn; and its levels of detail ([formats/wdb.md](formats/wdb.md)).
