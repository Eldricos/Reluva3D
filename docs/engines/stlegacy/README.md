# The Star Trek: Legacy engine

For *Star Trek: Legacy* (Mad Doc Software, Bethesda Softworks, 2006), a
real-time tactics game of fleets in space, and for that one game: its
program is Mad Doc's own. Engine id `stlegacy`, in `src/engines/stlegacy/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Star Trek: Legacy | `stlegacy` | Bethesda Softworks, 2006 | Windows, one DVD | English 1.0, 1.1 and 1.2 ([signatures](systems/game-files.md#telling-releases-apart)); any other by its files' names, as an unknown release | Recognised, and imported from its DVD or an installed folder, with the patches; not played yet |

The Xbox 360 version is another program, which this won't run.

## Where it stands

Recognised, as release 1.0, 1.1 or 1.2, and imported from an installed
folder or the DVD, with the official patches applied as it's copied
([systems/game-files.md](systems/game-files.md)). It isn't played
yet: started, it says so, and the launcher shows that. The first look at
the game's files is done, and the plan made from it
([PLAN.md](PLAN.md)). The probes are done
([systems/running.md](systems/running.md)): in Reluva's x86 interpreter,
all 19 missions' DLLs load and run their start against the game's side
made up. The hosted spike is done: with the stand-ins of phase 4,
Direct3D 9 a device that records and draws nothing among them, the
program's start plays its logo movies and reaches its main menu, and,
played by a script by the host's clock (`reluva-tool stlegacy run`),
begins the campaign and plays campaign mission 1's opening at 44 frames
a second or more, and the busiest skirmish there is, four fleets, whose
battle runs at about 30, below it for much of the time. So [the
gate](PLAN.md#the-gate) chose a native engine, with the missions' DLLs
hosted; the hosted program stays as a probe of what the original does.
The native engine's readers are done: `db.pak`, the object definitions,
the XML, the C-like settings, `config.cfg`, the sound database, the
sprite tables, the maps and the models all read, every file of each
release but the 11 models the program refuses or would read past the
end of, and files are found as the program finds them
([systems/game-files.md](systems/game-files.md#reading-the-games-data)).
The data viewer shows them, a page for each kind, with the textures,
sounds, music and movies ([systems/viewer.md](systems/viewer.md)).
The renderer's phase has begun: the effects are surveyed
([research/effects.md](research/effects.md)), and the shared renderer has
texture stages and render targets ([renderer3d-plan.md](../../renderer3d-plan.md));
no effect is drawn yet.
The native game has begun ([systems/native-game.md](systems/native-game.md)):
in developer mode, *Developer: Native Game* starts the campaign's first
mission's map, its objects made from their definitions and drawn, its
DLLs run against the native interface; nothing moves yet.

## Using it

In the launcher, from the DVD, or from the game installed with the DVD's
own setup on Windows (patched there or not):

- ***Import Game...*** with the DVD (a drive, a folder of its files, the
  folder holding its image, or the image) takes the game's files out of
  the setup's cabinets into a folder of its own, laid out as the setup
  installs them, `DirectX/` left out; nothing on the DVD is run. For 1.0,
  14,489 files, 3,172 MB, about a minute from an image on a local disk.
- ***Add Game...*** with the installed folder (the one holding
  `Legacy.exe`) adds it where it is.
- ***Import Game...*** with it copies it into a folder of its own:
  every file but `DirectX/`, Microsoft's DirectX setup, which the game
  doesn't need in Reluva. For 1.0, 14,489 files, 3,172 MB.
- **A DVD whose setup Reluva can't read** (a cabinet missing or
  damaged) says why, and *Add Installed Game...* takes the folder the
  DVD's own setup installed.
- ***Add Patch...*** on an import takes the official patches,
  `STL_patch_v1.1.exe` and `STLegacyv1.2.exe` (either, or both in turn),
  their files laid over the game's as their setups lay them; nothing of
  them is run. ***Apply Patch...*** does the same to a game in the
  library ([systems/game-files.md](systems/game-files.md#patches)).
- **Another release's folder** (the German edition, Direct2Drive's
  download, or a changed file) is added as "Star Trek: Legacy (unknown
  release)", with no version, and its import says why.

### In the launcher

- **Details:** from `src/engines/stlegacy/metadata/stlegacy.ini`; the
  compatibility is *Detection only*.
- **Icon:** `Legacy.exe`'s own.
- **Window title:** "Star Trek: Legacy", with the version (1.0, 1.1 or
  1.2) and "English" for a known release; the name alone for an unknown
  one.
- **Manual and Documents:** `Readme.txt`, 1.2's `STLegacy_1.2_Notes.txt`
  where the patch put it, and `license-enus.rtf`. There is no manual file.
- **Verify Game Files:** every file of the release, missing or damaged,
  by a table of each release's files built in: a damaged one named, a
  missing one counted by its folder (the table names no file, but the
  four detection knows); about ten seconds
  ([systems/game-files.md](systems/game-files.md#checking-it)).
- **Starting it:** it can't be played yet, and says so. Continue Game,
  manual pause and the frame cap aren't offered, each with that reason.
- **Game Controls:** none: the game isn't played, so there's nothing to
  remap yet. Its own controls screen and key files (`ui/controls.xml`,
  `Input.map`) aren't reviewed (*Not reviewed*).
- **Saves:** none yet. The original keeps its saves and profiles in
  `My Documents\STLSave`; once the game plays they go under Reluva's save
  folder for it.
- **Discs Needed, Missing content:** not needed. The setup copies the
  whole game, and the program checks for no disc.
- **Patches and expansions:** the official patch is offered for 1.0 and
  1.1, and installed for 1.2; none for an unknown release. No expansion
  is known.
- **Players and controllers:** one player at the computer; its
  multiplayer is over the network. Joystick events aren't declared, as
  nothing is read yet.
- **Settings:** none of its own yet, for the game or the engine.
- **The data viewer:** `reluva-viewer <its name in the launcher>`, or
  `reluva-viewer <the install>`: its pages, Models, Chunks, Textures,
  Sprites, Fonts, Sounds, Music, Movies, ODFs and Maps, and their keys,
  are in [systems/viewer.md](systems/viewer.md#in-reluva). Tab moves
  between them, Esc leaves.

## This folder

| Page | What's in it |
|---|---|
| This page | The game, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The goal, the phases and the decisions |
| [systems/game-files.md](systems/game-files.md) | The game's files: the install, its releases and how they're told apart, what an import copies |
| [systems/viewer.md](systems/viewer.md) | The data viewer: its pages, what each shows of the game's files, and what it can't |
| [systems/effects.md](systems/effects.md) | The effects and the post-process chain: the techniques chosen, their passes and states, the shadow maps |
| [systems/scene.md](systems/scene.md) | A map's scene: its objects placed, its lights and which each draw is given, the shadows' casters |
| [systems/native-game.md](systems/native-game.md) | The native game: the world made from a map, the game cycle, the missions' DLLs hosted and the game's side of their interface, what STL12 calls |
| [systems/ai.md](systems/ai.md) | The AI's attacks: the order to attack, the manoeuvre drawn, the flyby and the cloverleaf, the reaches, the draws given from the hosted trace |
| [systems/combat.md](systems/combat.md) | Weapons and damage: a craft's systems, hull and shields, a hit taken, the random numbers, recharge, repair, death, the teams' strengths, the slots |
| [systems/camera.md](systems/camera.md) | The camera and the cinematics: the cineractive director's shots, their curve and pace, the camera they make, the fade, the chase camera's settings |
| [systems/running.md](systems/running.md) | The game's own code run in Reluva's x86 interpreter: what it calls that nothing stands in for, how far the program's start gets, the missions' interface |
| [research/](research/README.md) | Working notes: the first look at the game's files (the program, the missions, the data, graphics, sound and movies, the disc and install, published sources), and what to record on the original |
| [research/to-record.md](research/to-record.md) | What to record on the original, for a person with Windows and a Direct3D 9 card |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

| [formats/pak.md](formats/pak.md) | `db.pak`, the object definitions already read |
| [formats/odf.md](formats/odf.md) | Object definitions (`.odf`): lines, includes, the first key winning, values |
| [formats/c-headers.md](formats/c-headers.md) | Settings as C declarations: `RTS_CFG.h`, the AI's `.aip` and `.frm` |
| [formats/database.md](formats/database.md) | The sound database: its class headers and CSV tables |
| [formats/config-cfg.md](formats/config-cfg.md) | `config.cfg` and `myconfig.cfg` |
| [formats/key-map.md](formats/key-map.md) | The key bindings: `input.map` and `user.map` |
| [formats/xml.md](formats/xml.md) | The interface's and string tables' XML |
| [formats/spr.md](formats/spr.md) | Sprite tables (`.spr`): sprites, their animations, sprite nodes, emitters and decal materials |
| [formats/sol.md](formats/sol.md) | Maps (`.sol`): the stream's records, the multiplayer description, the world's settings and objects |
| [formats/m3d.md](formats/m3d.md) | Mad3D models (`.m3d`) and the chunk files: nodes, meshes, face groups, channels |

More pages in `formats/` and `systems/` come as the code that relies on
them is written.

## Code

| Path | What |
|---|---|
| `stlegacy.cpp` | The `MetaEngine` (name, what the launcher says of the game, making an `Engine`) and the `Engine`, which says the game can't be played yet |
| `detection.cpp`, `detection.h` | The releases' table, an unknown release, the import from an installed folder or the DVD, and Verify Game Files' checks |
| `metadata/` | The game's details for the launcher (`stlegacy.ini`) |
| `host/` | The program and its network library in the x86 interpreter, the process set up as a host would (`GameProcess`), and the probe of its start (`probeStart`) |
| `missions/` | The missions' interface as `Legacy.exe` has it (`script_interface`), the game's objects made up (`FakeGame`), and the probe that loads and runs a mission's pair of DLLs (`probeMission`) |
| `formats/` | The readers of the game's files: `db.pak` (`pak`), object definitions (`odf`), C-like settings (`c_header`, on `c_tokens`), the sound database (`database`), `config.cfg` (`config`), sprite tables (`sprite_table`), maps (`sol`), models (`m3d`) |
| `game_files.cpp`, `game_files.h` | The install as the program finds its files (`GameFiles`): the file system's order, the item cache's folders, `db.pak` or the loose object definitions, textures and models by name |
| `pages/` | The data viewer: its pages (`makePages`), what they share (`ViewerData`, `ListPage`, the drawing), and the viewer's `MetaViewer` |
| `tools/` | `reluva-tool stlegacy` commands (`reluva-tool help stlegacy` lists them): `files`, `hashes`, `verify`, `start`, `run` and `mission`; `pak`, `odf`, `xml`, `headers`, `config` and `tables` (`data.cpp`); `spr`, `maps` and `models` (`assets.cpp`), with what the two share in `listing.h`; `pages` and `page`, the viewer's pages without a window (`pages.cpp`) |

## Tests

- `reluva-tests stlegacy` runs its unit tests (detection, import, the
  program's start, the missions, the text-like data, and the sprite
  tables, maps and models, on files made in the tests) and its
  engine test, with the viewer's pages (`tests/engines/stlegacy/`).
- Its game-files test, with your own install:
  [TESTING.md](TESTING.md#the-game-files-test).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Mad3D:** Mad Doc's 3D engine and its model files (`.m3d`)
  ([graphics.md](research/graphics.md#models)).
- **ODF:** an object definition, a text file of keys that defines a ship,
  weapon or other object; packed into `db.pak`
  ([data-files.md](research/data-files.md)).
- **DSL and DRL:** a mission's script (`*S.dsl`) and its rules
  (`*R.drl`), each a Windows DLL ([missions.md](research/missions.md)).
- **`ScriptInterface`:** the C++ object through which the mission DLLs
  call the game ([missions.md](research/missions.md)).
- **SOL:** a map file (`.sol`)
  ([sol.md](formats/sol.md)).
