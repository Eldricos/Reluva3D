# The Star Trek: New Worlds engine

Star Trek: New Worlds (Interplay, 2000), a real-time strategy game of
colonies on alien planets. An engine for this one game. Engine id
`newworlds`, in `src/engines/newworlds/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Star Trek: New Worlds | `newworlds` | Interplay, 2000 | Windows | English retail, by `glblgame.cat`'s hash (`STNW.exe` need only be there, as patches replace it) | The single-player campaign and tutorials, playable from the game's front end |

## Where it stands

- **Playable from the front end:** the logos and intro, the main menu and
  its screens from the game's own dialogs and art, the single-player
  campaign for each race and the tutorials, each mission's briefing, play
  and debriefing, the campaign chain and its progress in `game.ini`, and
  each race's winning movie ([front-end.md](systems/front-end.md)).
- **Play** follows the game's own rules as traced in `STNW.exe`: the
  economy, bees and construction, combat, movement, the computer's sides,
  the scans and captures, the Tricorder and interface, the planet's
  drawing and sound ([systems/](#this-folder)). Reluva's own mission scripts
  follow each mission's logic ([mission-scripts.md](systems/mission-scripts.md)).
- **In the launcher:** Game Controls (the game's keys, mouse and wheel
  moved to other keys, buttons or a controller), the launcher's pause, 30 to
  60 frames a second, Verify Game Files, and no saves, as the game has none
  ([saves.md](systems/saves.md)).
- **Mods and translations:** a mod's files are read in place of the
  game's, a member of the archives among them
  ([content.md](systems/content.md)); a translation pack gives the
  briefings, objectives, mission titles and messages in another
  language, in any script, the fonts given the letters they lack
  ([translation.md](systems/translation.md)).
- **Not yet:** multiplayer; what each script can't express yet
  ([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#not-yet-as-the-original)).
- **The data viewer** (`reluva-viewer`, or Tab on the main menu) shows the
  game's archives and their files: missions, models, maps, textures,
  sounds, strings and fonts.

What's left is in [PLAN.md](PLAN.md).

## Using it

- **Add the game's install folder** with *Add Game...* in the launcher.
  The intro and the races' winning movies are on the CD, in its `MOVIES`
  folder, which installing the game doesn't copy: copy that folder into the
  game's folder to see them. The front end needs the install's `STNW.exe`
  (its dialogs and art are read from it).
- **The game** opens at its main menu. Single Player Campaign: a race, or
  Tutorial, then a mission and Play. The keys in play are the game's, as
  its `Readme.txt` lists them ([interface.md](systems/interface.md#keys));
  the launcher's Game Controls can move them.
- **The data viewer:** `reluva-viewer` with the game, or Tab on the main
  menu. **Tab** switches between the pages, and **Esc** leaves:
  - **Missions** (`level.dat`'s list) show their map with the briefing
    over it: **Up/Down** turn the briefing's pages, **B** hides it, **J**
    picks the side of a joint mission; **Space**, **N** and **P** play its
    voice clips, **M** the planet's music; **Enter** plays the briefing
    step by step (**Backspace** stops); **X** steps through the mission's
    script (**Z** stops); **I** shows the game's interface over the map;
    **G** runs the mission as the game does (loading, briefing, play,
    report), **F3** plays on the map. The map page's keys work too.
  - **Models:**
    - drag (or **W/A/S/D**) rotates, the wheel (or **+/-**) zooms, **Space**
      spins, and **R** resets the view;
    - **P** shows one part at a time, **N** selects the next, and **K** plays
      its animations (or sweeps its turret);
    - **L** shows outlines, **U** texture-coordinate checks, **T** turns
      textures off, **C** colours faces by texture number, and **B** shows
      back faces;
    - **G** changes how alpha layers are used: by default glow in `_g`
      textures and transparency in the others;
    - **H** switches smooth or flat shading, and **M** shows the model's
      points (from its `.mdl`).
  - **Maps**, built from their ground tiles:
    - drag rotates, the wheel zooms, **W/A/S/D** move, **Q/E** turn, and
      **Left/Right** picks the next map;
    - **T** shows textures, **G** colours the ground by its terrain codes or
      shows resource deposits, and **O** shows the placed trees and rocks;
    - **H** switches smooth or flat shading, **K** shows the walls between
      levels, and **L** shows outlines.
  - **Sounds:**
    - **Space** (or **Enter**) plays or stops the selected one;
    - **A** plays each as it's selected;
    - **F** lists every copy of the sounds the archives store more than
      once.
  - **Strings:**
    - **Left/Right** picks a table;
    - **Up/Down**, **PageUp/PageDown** and **Home/End** scroll, and **+/-**
      change the text size;
    - **F** switches to the game's fonts.
  - **Fonts:** **Left/Right** picks one, **+/-** change the size, and **B**
    outlines the glyphs' boxes.

  Everywhere, **Left/Right** step through the page's items and **F**
  cycles its filters.
- **`reluva-tool newworlds`** has commands for the game's files and for
  running missions headless ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-tools)).

## What the game is made of

From a clean install of the English Windows retail release, and the same
install with an unofficial fan patch applied, compared file by file
(October 2026). Its identification hashes are in
[REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#sources).

### The files

- `*.cat`: archives ([cat.md](formats/cat.md)), all 24 read:
  - per side: `fed` (Federation), `kli` (Klingon), `rom` (Romulan), each with
    `actor`, `build`, `gui`, `misc`; and `for` (the native races: Hubrin,
    Metar, Taubat, one Orion unit) with `actor`, `build`, `misc` but no `gui`
  - per planet type: `alnwrld`, `alpwrld`, `deswrld`, `icewrld`, `redwrld`, `vlcwrld`
  - shared: `glblgame`, `glblgui`, `misc`

  24 in all, every one in the install.
- `game.ini`, `level.dat`, `olevel.dat`, `kapla.rse`: the screen size and campaign progress, and the mission lists ([level.md](formats/level.md)).
- `Media/`: standard MP3 and WAV files ([media.md](formats/media.md)).
- `SFC2.BIK` plus the movies on the CD: Bink video. A clean install doesn't
  copy the `MOVIES` folder to the hard disk ([media.md](formats/media.md#movies)).

### Not needed by Reluva

Miles Sound System (`Mss32.dll`; its plugins: `*.flt` filters, `*.asi`
codecs such as the MP3 decoder for `Media/`, `*.m3d` 3D-sound providers), electronic
registration (`EReg*`, `Reg*`, `ERHttp*`), the defunct Mplayer online service
(`mplaynow*`, `MPLAYNOW/`, `NewWrlds.mpi`), `kapromo.exe` (promo trailer),
`DX7Aeng.exe` (DirectX 7 installer), and `BINKPLAY.EXE`.

### Fan patch differences

Changed: `fedactor.cat`, `foractor.cat`, `kliactor.cat`, `romactor.cat`,
`rombuild.cat`, `alpwrld.cat`, `game.ini`, `level.dat`, `olevel.dat`,
`kapla.rse`, `Readme.txt`, `BINKPLAY.EXE`, `Media/StarTrek.wav`.
Added: `vars.ini`, `screen.png`. The executable is unchanged.

### `Readme.txt`

The retail readme (Windows-1252 text), from the release install, describes the game's behaviour,
which the data files don't:

- **Difficulty is the race played:** Klingon novice, Federation average,
  Romulan expert. The tutorials are in the Single Player Campaign menu.
- **Hot keys:** Tab full-screen tricorder; Space jump to the last reported
  event; Home the colony hub; V vehicle menu (with a vehicle yard), B
  building menu, C construction queue; Shift+V / Shift+B cycle units /
  structures; F1 full 3D camera, F2 isometric, F3 close-up isometric, Q cycle
  cameras; Z / X record / recall a camera position; A, T, S, P select all
  APCs, tanks, science vehicles, photon artillery; Ctrl+1-5 set a group, 1-5
  select it, Shift+1-5 jump to it; Esc quit to the menu; Pause.
- **Isometric camera:** left click selects, right click cancels, double
  left click (with units selected) opens the Playbook (orders); the pointer
  at the screen edges or the arrow keys scroll; Ctrl+left / right click and
  numpad 8 / 2 zoom; numpad 4 / 6 rotate.
- **Full 3D camera:** "associated" with a unit or structure after a double
  left click (orbits and follows it) or free (right click); double right
  click on the terrain or the tricorder jumps there; arrows move and strafe;
  numpad 4 / 6 rotate, 5 reverse, 8 / 2 zoom, 7 / 1 raise / lower, 9 / 3 or
  PageUp / PageDown pitch.
- **Multiplayer** (DirectPlay over TCP/IP, IPX or modem): 2 or 3 players, up
  to 6 in co-op; won by destroying the opponents' colony hubs, making their
  objectives impossible, or completing all objectives first. The campaign
  levels are the eight joint missions (Into the Arena ... The Lost Tribes);
  the head-to-head levels the six D maps, named as in `kapla.rse` (Lupercal
  Jade ... Pellion Red; see [level.md](formats/level.md)), so that file is the
  shipped mission list's naming.

## This folder

| Page | What's in it |
|---|---|
| This page | The game, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | What's left to do |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |
| [research/](research/README.md) | Working notes: the recordings of play and the dated traces |

**Formats** (`formats/`):

- [cat.md](formats/cat.md): the `.cat` archives, and the resource ids.
- [exe-tables.md](formats/exe-tables.md): the tables in `STNW.exe`.
- [level.md](formats/level.md): `level.dat`, `kapla.rse` and `game.ini`.
- [gmf.md](formats/gmf.md): `.gmf` maps, their tiles, decor and nodes.
- [geo.md](formats/geo.md): `.geo` models.
- [mdl.md](formats/mdl.md): `.mdl` model descriptions and their material lists.
- [arf.md](formats/arf.md): `.arf` animation frames.
- [lbp.md](formats/lbp.md): textures.
- [fif.md](formats/fif.md): fonts.
- [stb.md](formats/stb.md): string tables.
- [wav.md](formats/wav.md): the archives' sounds.
- [media.md](formats/media.md): `Media/` and the Bink movies.
- [gui.md](formats/gui.md): the GUI archives.

**Systems** (`systems/`):

- [front-end.md](systems/front-end.md): the front end and the campaign.
- [briefings.md](systems/briefings.md): briefings and debriefings.
- [starts.md](systems/starts.md): how a mission starts.
- [game-tick.md](systems/game-tick.md): the game tick.
- [economy.md](systems/economy.md): mining, refining, power, stores and production.
- [bees.md](systems/bees.md): bees, docks and transports.
- [construction.md](systems/construction.md): building, upgrades, demolishing and repairs.
- [crew.md](systems/crew.md): crew, officers, research and training.
- [combat.md](systems/combat.md): sides and combat.
- [field-work.md](systems/field-work.md): scans, captures and the missions' watches.
- [ai.md](systems/ai.md): the computer's sides.
- [movement.md](systems/movement.md): movement and routing.
- [mission-scripts.md](systems/mission-scripts.md): mission scripts.
- [fog-of-war.md](systems/fog-of-war.md): the fog of war.
- [interface.md](systems/interface.md): the play screen's interface, keys and cursors.
- [tricorder.md](systems/tricorder.md): the Tricorder.
- [camera.md](systems/camera.md): the play cameras.
- [rendering.md](systems/rendering.md): drawing the planet.
- [sound.md](systems/sound.md): sound.
- [saves.md](systems/saves.md): saves and savestates.
- [content.md](systems/content.md): mods.
- [translation.md](systems/translation.md): translations.

## Code

`src/engines/newworlds/`:

| Path | What |
|---|---|
| `newworlds.cpp` | The `MetaEngine` (detection, the launcher's capabilities, Verify Game Files) and the `Engine` |
| `formats/` | The game's files: archives, textures, models, maps, fonts, strings, the mission lists, `game.ini`, and the executable's tables |
| `game/` | Play: the world, economy, computer sides, field work, scripts and their effects, briefings, savestates; `game/scripts/` the mission scripts |
| `render/` | Drawing: the world view and its cameras, models, ground textures, star systems, movies |
| `ui/` | The front end, a mission's run (briefing, play, report), its panels, input and sound, the cursors and controls |
| `pages/` | The data viewer's pages |
| `tools/` | `reluva-tool newworlds` commands (`reluva-tool help newworlds` lists them) |
| `metadata/` | The launcher's entry for the game |

## Tests

- `reluva-tests newworlds` runs its unit tests and its engine test
  (`tests/engines/newworlds/`).
- A game-files test isn't there yet: see
  [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Bee:** the colony's small craft: construction, worker and cargo bees
  ([bees.md](systems/bees.md)).
- **Block:** 2 × 2 tiles of a map, 16384 units across; a tile is 8 × 8
  movement nodes ([gmf.md](formats/gmf.md)).
- **Model description:** a `.mdl` file, a model's parts, states and
  materials ([mdl.md](formats/mdl.md)).
- **Script node:** a record of a mission's logic in `STNW.exe` (a timer, a
  raid, a spawner…) ([mission-scripts.md](systems/mission-scripts.md)).
- **Raid:** a script node watching a scan, a capture or a destruction
  ([field-work.md](systems/field-work.md#raids)).
- **Tick:** 50 ms of play ([game-tick.md](systems/game-tick.md)).
