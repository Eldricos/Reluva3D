# LEGO Island: testing

## Automated checks

### Unit tests

`tests/engines/legoisland/unit/`, a file per topic, each a suite
`legoisland.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `legoisland.unit.detection` | Recognising the game's releases: an unknown release by its files' names, in any case; `LEGO1.DLL` without the world database isn't the game |
| `legoisland.unit.obj` | The SI files' 3D objects, built in the test: an animation with and without the camera, textures with old bytes after a name, a model taking a part's LODs, a path of two faces with a trigger; an object's data without its last 0 |
| `legoisland.unit.scene` | The data viewer placing an animation's nodes: keys between and outside their times, a turn the short way round, a child moved and turned with its parent, a showing key hiding a node |
| `legoisland.unit.si` | SI files, from one built in the test: the objects, a select, pieces split across buffers with a pad chunk and filler, rebuilding a `.bmp`, `.wav` and `.flc`, and an event |
| `legoisland.unit.turning` | Turning by time, on the code it patches built in the test and run by the interpreter: unpatched, the same turn whatever the frame's time; patched, as unpatched at 20 frames a second, a third of it at 60, a quarter second's for a longer frame; code not as expected left alone |
| `legoisland.unit.wdb` | `WORLD.WDB`, from one built in the test: a world, the shared textures (one with a second picture) and part, a part's LODs and meshes (corners given again, texture coordinates beside them), a model's animation and ROIs (one with an empty LOD, one taking a part's), and files cut short or with wrong offsets |
| `legoisland.unit.dta` | A world's `*INF.DTA`, from one built in the test: its animations and their models; files cut short, too long, or of another version |
| `legoisland.unit.import` | Importing: from the CD (its readme beside the program, not Mindscape's Windows 95 guide), from an install with the CD added after, what each note says is missing, and a folder with neither |

### The basic engine test

`legoisland.engine` (`tests/engines/legoisland/engine.cpp`), without the
game's files: a small install of its own (the files' names, made-up
contents), taken through what playing does short of the game's own
program, against its record (`data/engine-record.txt`):

- the install found, and planned for import with a copy of the CD's
  scripts beside it;
- the engine's options, their defaults the same as nothing set, and the
  settings each makes (frame rate, turning, the setup's registry values,
  the 3D device, the joystick);
- frames held to 60 and 20 a second, and unheld, on a made-up clock: a
  late frame shown when it's ready, the next ones not hurried;
- the process's registry as the installer and the setup leave it, then
  with settings, and the joystick reported;
- the machine's settings read, set and unreadable, and the process told
  of them, unset (no profile, 1000 MHz, no version or loader) and set
  (the profile, clock and version asked for, and the version's loader);
- the program loaded, played on its thread and run by the engine as the
  launcher runs it, each stopping with the error it should;
- Verify Game Files, on the install with a world database and SI
  archives each the least its reader takes: whole, it passes; a missing
  file, a damaged archive or world database, and an archive cut short
  are each named, and the files left whole aren't.

The game-files test (below) runs the program itself.

### The game-files test

<!-- Once it has one: with your own copy of the game, what it runs and
what its records hold. See docs/DEVELOPMENT.md, "Engine tests". -->
With your own copy, imported (`tests/engines/legoisland/gamedata.cmake`,
ctest `legoisland.gamedata.<step>`, label `gamedata`): the game's folder
from `RELUVA_LEGOISLAND`, or the launcher's entry for it.

```sh
RELUVA_LEGOISLAND=/path/to/LEGO-Island ctest --test-dir build -L gamedata
```

Acts 2 and 3 start from saves, as the walk to the jail can't be steered
reliably: `RELUVA_LEGOISLAND_SAVES` names a folder holding `act2` and `act3`,
each a save folder of the game's (`G0.GS`, `History.gsi`, `Players.gsi`),
its first player the one saved. They're a tester's own and stay out of the
repository; the records begin with their checksums, so other saves make
other records. Without it those two steps are skipped.

| Step | What it runs |
|---|---|
| `release` | What the game is (`detect`), and Verify Game Files on it (`verify`): every file the release needs, the archives read whole |
| `scripts` | Every SI file's header and events (`si-info`, `si-events`) |
| `world` | `WORLD.WDB` read (`wdb-info`) |
| `animations` | Every world's animation list, each animation found (`dta-check`) |
| `turning` | The same route, then the left arrow held 40 frames once Pepper's arrival is over (frame 9000): that `LEGO1.DLL` was patched to turn by time, and how far she turned, in the state and the frames at 9001 and 9501 |
| `island` | The game run on a fixed clock from a new save folder: the intro skipped, a player registered, Pepper dragged to the pizzeria, out on the island to frame 7000; its state, a frame every 1000 and its save files, as checksums (`run -fixed-clock 20000 -until 7000`) |
| `build` | A player registered, Pepper dropped on the boat: the lifeguard hut, its baseplate clicked, the jet-ski's build screen, a piece clicked (its colours and decals offered) and one dragged, to frame 14500 |
| `elevator` | The elevator ridden from the lobby to the observation deck, to frame 6000 |
| `players` | A player registered and the game quit through its door (the green brick): its saves written, the credits, its end; then on the same save folder a second player registered, the first's save moved along (`G0.GS` to `G1.GS`, checked) |
| `act2` | From a tester's save just after the Brickster's escape: the first player taken from the register book, Act 2's opening (the escape, the police and the islanders) and Pepper on the jail's island, a few steps walked |
| `act3` | From a tester's save at the helicopter's start: Act 3's opening and its cockpit over the island, flown up, a pizza thrown |

The records, in `tests/engines/legoisland/data/gamedata/english-1.0/`,
hold only checksums, counts and summary lines. The `island` run's clock
follows the instructions run, and its threads take turns by them, so it
repeats exactly on one machine (two runs: the same instructions, state,
frames and save files). The records were made in December 2026 with
Reluva's own maths functions, the same on every system
([maths.md](../../common/maths.md)), from an import of the CD; Acts 2 and
3's from the tester's saves whose checksums begin their records.
The state is a checksum of all the processor's memory, Reluva's own stand-ins
in it, so code added for another game can change it with nothing else
moving: keep a baseline of your own before making changes
(`RELUVA_GAMEDATA_RECORDS`, [DEVELOPMENT.md](../../DEVELOPMENT.md)).
If a change is meant, run again with `RELUVA_GAMEDATA_UPDATE=1` and
review the records' diff.

### What the automated checks don't cover

<!-- What only a person playing can check. -->
- The data viewer's SI page: that its stills look right and its sounds
  and animations play at the right speed; checked by eye on the English
  1.0 release.
- The data viewer's `WORLD.WDB` pages: that the textures look right, and
  the models come out whole, their pieces in place, their textures the
  right way round; checked by eye on the English 1.0 release.
- The data viewer's animation-list page: that each world's circles and
  models fall where its scenes play; checked by eye on the English 1.0
  release.
- The data viewer's SI 3D page: that the SI files' models come out
  whole, and their animations play smoothly with every piece in place,
  through their own cameras too; checked by eye on the English 1.0
  release.
- Since main's DirectSound, joysticks and Direct3D 5 stand-ins took the
  place of the engine's own (December 2026), not yet checked by a
  person:
  - the sound, by ear: the music, the voices, the bricks' 3D chirps
    (falling off with distance) and the race's sounds;
  - a joystick moving the player, when the settings use one;
  - the *3D Device* (the Graphics page's *Renderer*) setting's list of
    devices, now that the hardware
    device describes a software side too.

#### The launcher, by hand

<!-- What the launcher does for the game that only a person can check
(launcher-integration.md, "Checking by hand"). -->
With your own copy, in the launcher; *to try* until a row in *Last
checked* says otherwise:

- **Adding it:** an install alone added, Scanned and Located: *Discs
  Needed*, and *Add Disc...* with the CD (or a copy) leading to Import
  Game, Import waiting until both parts are in; the CD itself, or an
  import, added as it is.
- **Files:** one deleted, then restored: the details panel says so, and
  Verify Game Files names it; an SI archive damaged, and named; the
  folder moved and Located.
- **The library:** the icon (`ISLE.EXE`'s), and the generated one with it
  gone; the details panel (its facts, Unsupported, *None: its controls
  are fixed*); the window title's options; *Manual and Documents* listing
  the readme.
- **Losing focus:** in the Information Center, out on the island and in
  a race, the window losing focus and coming back: the picture dimmed and
  still, no sound, the race's clock stopped meanwhile, nothing held down
  after (an arrow held as it went).
- **Saves:** Backup and Restore taking `History.gsi`, `Players.gsi` and
  the `G*.GS` saves with the game.
- **Display and sound:** fullscreen and back, the window resized, the
  pointer, F12's screenshots (none of a paused frame), the master volume.
- **Play statistics** after a session.

## A playthrough by hand

<!-- A checklist of what to try, in the order a player meets it. -->
In the engine, on a new save folder, against the original (played, or
recordings of it). Each item says how far it's been checked: *scripted*
(`reluva-tool legoisland run` and its frames, by eye), *played* (in the
engine, by a tester), or *to try*.

1. **The intro:** the LEGO Media, LEGO and Mindscape logos, then the
   flight over the island, with sound; a click skips it. *Scripted,
   played.*
2. **The Information Center:** the Infomaniac's welcome; the portraits'
   films; the radio; the left arrow to the elevator's lobby, the right to
   the score cube; the elevator to the observation deck and its
   controls (sun, moon, sky colour, the globe). *Scripted, played.*
3. **Registering:** a name spelled in the book and its tick; a second
   player; the history book. *A first and a second player: scripted;
   played.*
4. **Choosing a character:** each of the five dragged to each place on
   the map: the Information Center, the pizzeria, the boat, the race
   track, the gas station, the hospital, the police. *Scripted: all
   five to every place on the island; dropped on the Information Center,
   each leaves the player at the map, to check against the original.
   Played: to try.*
5. **The island on foot:** walking, turning (at the frame rate set),
   the islanders, the jukebox, the camera's height; its look against the
   original's. *Walking and its look at the pizzeria: scripted. Played.*
6. **Vehicles:** the skateboard, the bicycle, the motorcycle, the
   ambulance, the tow truck, the police car, the pizza deliveries.
   *Played.*
7. **Building:** the jet-ski, the helicopter, the dune buggy, the race
   car: built through, painted, ridden. *Played.*
8. **Races:** the jet-ski race and the car race, each to its end and its
   score on the cube. *Scripted as far as the race track and its race
   car's build room (the garage clicked); the races, steered, to try.*
9. **Act 2:** the Brickster's escape (a pizza from Mama taken to the
   jail), the bricks collected. *Its opening from a save: scripted.
   Played; the bricks' chirps, too loud far off, fixed (3D sound's
   rolloff) and heard again, much better.*
10. **Act 3:** the chase in the helicopter, and its end. *Its opening from
    a save: scripted. Played.*
11. **Saving and loading:** quit through the door, start again, the
    player taken from the book; a game in Act 2 or 3 picked up again.
    *Scripted: Act 1; Acts 2 and 3 from saves, Escape to the
    Information Center and its green brick, the game quitting and its
    save written, which loads back into its act. Played: Acts 2 and 3
    to try.*
12. **The credits**, after quitting through the door. *Scripted.*
13. **Settings:** each of the engine's (frame rate, who draws the 3D (the
    GPU: the output names it; how fast, against the processor), the 3D
    device, the island's quality, music, 3D sound, the game's cursor, a
    joystick) seen to
    take effect. *Scripted (`run -set`): each but the frame rate (the
    player's, in `legoisland.engine`) changing the frames or the
    program's calls. Played, and the GPU's speed against the
    processor's: to try.*

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 1 January 2027 | English 1.0 | Linux | `reluva-tool legoisland run` to the island with `-voodoo voodoo2` and `-set device=voodoo`: the game lists both drivers, makes its DirectDraw and Direct3D device on the Voodoo's, and draws there, all its 460,000 draws in 7,000 frames by the board's pipeline, its specular highlights as a second pass. The frames against the primary device's, dithered alike: on the island, 1.3 to 1.7% of pixels over a 5-bit step apart, nearly all darker, as the board's textured draws are, the rest at edges; before the highlights were the pipeline's, with Direct3D's code drawing them, 1.0 to 1.4% |
| 26 December 2026 | English 1.0, imported from the CD | Linux | The game-files steps before `act2` made again with Reluva's own maths functions: each run's instructions, frames and saves as recorded, but the state's checksum (Reluva's stand-ins for other games' engines, since the records were made, among the memory it covers) and the `players` step's quit, 120 instructions later. Acts 2 and 3's made again from the tester's saves the old records were made from (their checksums the same): instructions and saves as recorded, the state's checksum alone different |
| December 2026 | English 1.0 | Linux | The CD imported: its readme copied beside the program; `reluva-tool legoisland verify` on the import, all 30 files whole, then an archive cut short and another's header overwritten, each named, and an install alone missing the CD's 25. The program paused and let go on five times through `Player::pause`, as the focus pause does: each acknowledged at once, no frame shown in 1.5 s paused, play going on after. Every game-files step passing again |
| December 2026 | English 1.0 | Linux | The island, the race car's build room and Acts 2 and 3 with every stand-in call logged: no fog, decals, material or sort modes or texture colour keys asked for, so nothing of Retained Mode left unchecked there. The sky against the recording: the game's own default (`backgroundcolor` "set 56 54 68") gives exactly the colour drawn; the recording's sky, bluer, is a changed setting |
| December 2026 | English 1.0 | A tester's machine | Played in the engine: Act 2's bricks' chirps again, after the 3D sound's rolloff was fixed: much better, the near and far ones told apart |
| December 2026 | English 1.0 | Linux | Against a recording of the original (a walkthrough on video), by eye and by pixel: the race track's pit lane, the race car's build room, the beach by the lifeguard's hut, the Information Center. The 3D was 3/4 the size it should be (a viewport's field taken on the shorter side) and twice as bright where lights add up past white (Direct3D's lighting rule, not Retained Mode's): both fixed, the pit lane now 99 to the recording's 101, the build room's floor 66 to 65 and its yellow 186 to 192, the beach 148 to 159 |
| December 2026 | English 1.0 | Linux | `reluva-tool legoisland run`, by eye and by its calls: each of the five characters dragged to each place on the map, each reaching its place on the island but the Information Center, where the map stays; the race track's garage opening the race car's build room; from the Act 2 and 3 saves, Escape bringing up the Information Center's green and red bricks, the green one quitting the game with its save written; each setting with `-set`: the island's quality and texture, the software device and the game's cursor changing the frames, 3D sound off making no 3D sound buffers, music off four fewer buffers, the joystick polled, the 3D drawn on the GPU (software Vulkan) |
| December 2026 | English 1.0 | A tester's machine | Played in the engine, each found right: the intro; the Information Center, its portraits, radio, elevator and the observation deck's controls; registering, a second player and the history book; the island on foot; every vehicle and the pizza deliveries; all four builds, painted and ridden |
| November 2026 | English 1.0 | A tester's machine | Played in the engine through Acts 2 and 3: the escape, the bricks, the helicopter built, the chase and its end. The bricks' chirps sounded nearly as loud far off as close by, so two were hard to tell apart: the 3D sound's rolloff, fixed since |
| November 2026 | English 1.0 | A tester's machine, with a GPU | Played in the engine with *3D Drawn By* the GPU: nothing drawn wrong seen. Its speed against the processor's not yet compared |
| November 2026 | English 1.0 | Linux | Importing the CD; the data viewer on every SI file: the jukebox's stills, the intro's Smacker movie, the history book's letters, by eye |
| November 2026 | English 1.0 | Linux (virtual display) | Played in the engine: the intro (its logos and movie), skipped with a click; the Information Center, animating |
| November 2026 | English 1.0 | Linux | `reluva-tool legoisland run` with `-click` and `-shots`, by eye: the Infomaniac drawn and walking; a portrait's film; a name registered; the door's question, its bricks, the green one picked and the credits; the elevator and the island through its window; the score cube |
| November 2026 | English 1.0 | Windows (a tester) | Played in the engine: a second player registered; the Octan station's pillars beside the camera, one colour across each face, no seam where the screen's edge cuts them |
| November 2026 | English 1.0 | Linux | Turning by time: the left arrow held 40 frames, at about 85 frames a second (0.47 s), turned the player about 85 degrees, where by the frame it turned a full circle |
| November 2026 | English 1.0 | Linux | `reluva-tool legoisland run` on one save folder twice: a player registered and the game quit through its door, its three save files written; then the player taken again from the register book and out to the island |
| November 2026 | English 1.0 | Linux | The island at the pizzeria, by eye, against a screenshot of the original: its roads, markings and edges, its brightness. The jet-ski's build screen, its pieces clicked and dragged. In the engine (by a tester): the skateboard ridden; the jet-ski built and ridden |
| November 2026 | English 1.0 | Linux | `reluva-tool legoisland run` with `-click`, `-drag`, `-key` and `-shots`, by eye: a name registered and `Players.gsi` written; Pepper dragged to the pizzeria and out on the island; walked to the pizzeria and on with the arrow keys |
| November 2026 | English 1.0 | Linux | The viewer's animation-list page by eye: `ACT1INF.DTA` and `OBSTINF.DTA`, their circles and models on the map |
| November 2026 | English 1.0 | Linux (software Vulkan) | The viewer's SI 3D page by eye: `Chptr.mod`; the copter's build animation; Infomaniac's `iic001in`; the Brickster on his motorbike; `ACT2MAIN.SI`'s ambulance scene; Act 3's `tlp053in` from above and through its camera at 9, 25 and 55 s. The `WORLD.WDB` model page again (`carcomp`), its drawing now shared with this page |
| November 2026 | English 1.0 | Linux | `reluva-tool legoisland si-events` on all 26 SI files: all 33 events read |
| November 2026 | English 1.0 | Linux | `reluva-tool legoisland si-objects` on all 26 SI files: every 3D object read; the viewer's SI page drawing the build screens' textures, by eye |
| November 2026 | English 1.0 | Linux | `reluva-tool legoisland dta-check`: all 19 `*INF.DTA` files read, and each animation found in its SI file |
| November 2026 | English 1.0 | Linux (software Vulkan) | `reluva-tool legoisland wdb-info` reading every part and model of `WORLD.WDB`; its textures written out and looked at; the viewer's models by eye: the bricks, the ambulance, `carcomp` with its steering wheel from a part, the dune buggy's room, the pizzeria, the island |
