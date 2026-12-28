# The Fallen: testing

How Reluva's Unreal engine is checked on The Fallen: the automated
checks, the checks run by hand on the game's files, and what to try in a
playthrough.

## Automated checks

### Unit tests

`tests/engines/unreal/unit/`, a file per topic, each a suite
`unreal.unit.<topic>`, on data built in the tests (never the game's
files). `reluva-tests unreal` runs them, and `ctest` with the rest.

| Suite | What it checks |
|---|---|
| `unreal.unit.packages` | Compact indices, the package tables, properties, search paths and detection, the map extension, a dialogue table, a saved game's mesh state |
| `unreal.unit.textures` | Textures (stored and compressed), procedural and animated textures |
| `unreal.unit.sounds` | Sounds, their errors, and the streamed MP3s that stand in for the placeholders |
| `unreal.unit.levels` | The BSP model, actors, zone visibility, collision |
| `unreal.unit.meshes` | Meshes, the imported-model block, animation sets and poses, class defaults and mesh actors |
| `unreal.unit.script` | Compiled script read and written as text, the VM, settings written to the `.ini` files, and native binding sync (keys, keypad, mouse and joystick buttons) |
| `unreal.unit.content` | Mod profiles: a mod's folders over the game's packages, settings, text and music, choices, the layout, the start and its settings, scripts, config and save names a package can't lead out of their folders; the release's files for captured mods |
| `unreal.unit.translation` | Translations: the `.int` files' and dialogue tables' lines and keys, what a pack writes over them (quotes, Windows-1252, a section written twice), the game's text as the scripts' UTF-8 and the string natives counting letters, a font's letters built of its own, a pack's font in place of the game's, a pack written into a layer the game reads; a pack in another script written whole as UTF-8 and read back as the scripts get it, the HUD's capitals of Greek and Cyrillic |

### The basic engine test

`unreal.engine` (`tests/engines/unreal/engine.cpp`), without the game's
files: a small install of its own (a System folder with its `.ini` and
packages built in the test, a Textures folder), found as The Fallen, its
packages opened through the `.ini`'s search path, the level it would
start in read and a texture decoded, against its record
(`tests/engines/unreal/data/engine-record.txt`). Its Verify Game Files
case checks that the made-up install passes whole, and that a missing
package, a damaged one, a missing dialogue table and a track that isn't
an MP3 are each named.

### The game-files test

`unreal.gamedata.<step>` (`tests/engines/unreal/gamedata.cmake`), on your
own copy of the game: point `RELUVA_DS9FALLEN` at its folder (the one
holding System, Maps and Textures), or add the game in the launcher, and
run `ctest --test-dir build -L gamedata -R unreal` (see
[DEVELOPMENT.md](../../../../DEVELOPMENT.md#engine-tests)). Without
either the steps are skipped.

| Step | What it runs |
|---|---|
| `release` | What the game is (`reluva-tool detect`) |
| `packages` | Every package read: textures, sounds, meshes, levels, scripts (`unreal check`) |
| `points` | Every mesh's attachment points against its bones (`unreal points`) |
| `scripts` | Every class's compiled UnrealScript written as text (`unreal script -all`), with a checksum of all of it |
| `levels` | Every map's scripts run for 20 seconds, the player logged in (`unreal run -all`) |
| `play` | M04_KiraL1 played: the rifle drawn, the game saved and loaded back; a console `set` written and read again on M01_SiskoL1A (`unreal play`) |
| `content` | Mod profiles over the game: the files it finds with none, an empty profile and a test mod (`System/Default.ini` with a line more, a script's file), a rival's left out by choices, the game run with each, safe mode; the install and mods unchanged (`unreal content-check`) |
| `bindings` | DefUser.ini's bindings for each gameplay action beside the launcher's defaults (`unreal bindings`), movement and command actions: 56 of 56 |
| `translation` | The game's text exported as a pack, its tables checksummed, exported again over it, and checked; the English as its own translation checked: 4,808 lines, no problem (`translation-export`, `translation-check`) |
| `translation-play` | A made-up pack and the English as a pack, played on M04_KiraL1 with the rifle drawn: the HUD's labels the made-up pack's, a screen other than the game's; with the English, the game's own screen, and no file written (`unreal play ... translation`) |

Each command's output, with the game's folder and the timings taken out,
is checksummed, with a summary line, into a record in
`tests/engines/unreal/data/gamedata/<release>/`; there's one for the
English Windows release (`en`), made on Linux. The records hold only
checksums, counts and summary lines, none of the game's own content.
When a step differs, each command's full output is in the build under
`gamedata/unreal/<step>/`, with the previous run's beside it; if the
change is meant, run again with `RELUVA_GAMEDATA_UPDATE=1` and review the
records' diff. The runs are repeatable: the level's clock moves only with
its ticks.

### By hand

The game's files are also checked by hand with `reluva-tool`, from your
own copy of the game:

```sh
./build/reluva-tool unreal check "/path/to/DS9TheFallen"      # every package, texture, sound, level
./build/reluva-tool unreal info  "/path/to/DS9TheFallen/System/Engine.u"
./build/reluva-tool unreal props "/path/to/DS9TheFallen/Maps/<map>.unr" <export>
./build/reluva-tool unreal script "/path/to/DS9TheFallen" <class | Class.Function | -all <dir>>
./build/reluva-tool unreal run    "/path/to/DS9TheFallen" <map | -all> [seconds]
./build/reluva-tool unreal play   "/path/to/DS9TheFallen" <map> play wait 20 hold w 2 shot frame.ppm
./build/reluva-tool unreal points "/path/to/DS9TheFallen"     # attachment points against the meshes' precomputed places
./build/reluva-tool unreal ledges "/path/to/DS9TheFallen" M01_KiraL2   # places to pull up onto a ledge or catch one, duck under, swim into
./build/reluva-tool unreal ledges "/path/to/DS9TheFallen" M01_KiraL2 ladders   # the ladders, their width, a foot in water (also: steps, lights <effect>)
./build/reluva-tool unreal trace "/path/to/DS9TheFallen" M01_KiraL2 x y z x2 y2 z2 [ex ey ez]   # a box swept through the BSP
./build/reluva-tool unreal extract "/path/to/DS9TheFallen" <package> <export>   # a texture (.tga), sound or music
./build/reluva-tool avi-frames "/path/to/DS9TheFallen/movies/intro.avi" frames <frame>
./build/reluva --hash "/path/to/DS9TheFallen/System/DS9.exe" ".../System/Engine.u"
```

and fixing what `unreal check` reports: the version/licensee pair The
Fallen uses, and any place its layouts differ from stock UE1 (licensees
often added fields).

- **`unreal check <game folder>`** reads every package: textures (each
  animated one run for ten seconds), sounds, meshes, models, scripts, and
  the levels' attachment points. Its counts are on each format's page.
- **`unreal run <game folder> -all`** starts every map, logs the player
  in and runs 20 seconds of play, reporting the scripts' errors, natives
  not written, None accessed and how things moved
  ([level.md](systems/level.md)).
- **`unreal play <game folder> <map> <steps...>`** plays a level without
  a window, driven by steps, and takes shots (`shot <file.ppm>`) to look
  at ([playing.md](systems/playing.md)).
- **`unreal bindings <game folder>`** lists, for each gameplay action,
  the keys DefUser.ini binds to it and the launcher's default keys, with
  `DIFFERS` and what the game binds Reluva's keys to where they disagree.
  Keys are named as synchronization names them: from the game's
  `Console.KeyEvent` enum, the keypad, mouse and joystick by DefUser.ini's
  names found in it. A key listed as `native only` has no launcher token.
  Its output changed when those buttons became tokens, so the `bindings`
  record waits for a run with the game (`RELUVA_GAMEDATA_UPDATE=1`).

- **`unreal fonts <game folder>`** lists each font of the game's
  packages and the codes of the letters it draws; `unreal fonts <game
  folder> <font> <letters> <out.ppm>` draws a font's letters (`E`,
  `È`...), its own or built of them, four times their size, and says
  which.
- **`unreal play <game folder> <map> translation <pack> ...`** plays
  with a translation pack, its files written to a folder of the run's
  own and read over the game's, as the engine's start lays them; it
  prints the files it wrote.

### What the automated checks don't cover

Everything that needs The Fallen's own files: the unit and engine tests
use data built in the tests. And how the game looks and sounds against
the original: that's checked by eye and ear, against recordings. Play's
handing of the keypad, the right and middle mouse buttons, the wheel and
the joystick's buttons and hat to the game's bindings needs a level
running, so it's checked by hand: in a level, the wheel selects weapons,
the middle button holsters, a joystick's first button fires.

### In the launcher, by hand

Not yet checked with the game's files: Verify Game Files with files
missing and restored, and Locate Game; the icon and the details panel;
the window title's options; focus loss and return (timers, sound); each
control in Game Controls with keyboard, mouse and controller, and the
controller monitor's Live Action Preview; Continue Game; manual pause
(sound, held keys, timers, animation, physics, quitting while paused);
the frame range at 60 and 120 with VSync on and off; the release notes
from Documents; play statistics after a session.

## A playthrough by hand

In the order a player meets it:

1. **The start.** `reluva` plays the intro movie with its sound; Esc,
   Space or Enter skips it. Then the title, the credits and the main
   menu.
2. **New Game** travels to the opening (`CM01a_SW`, the space flyby and
   bridge scene, then M01_SiskoL1A): the cut scenes' cameras, subtitles
   and letterbox as in the original.
3. **Playing a level:** moving, jumping, crouching, firing; the camera
   following and pulling in out of walls; climbing ladders, hanging from
   ledges and pulling up onto them; swimming.
4. **The AI:** guards spotting, hearing and searching for the player,
   their lines; friendly characters following their paths.
5. **Hails** over the communicator: requests for supplies, beamed down in
   the beam-down zones; reports; signing off.
6. **The HUD and the info pad:** the objectives, documents and the
   tricorder's readings.
7. **The options window** with the mouse, its settings changing the game
   as it goes (the volumes among them).
8. **Saving and loading:** F6 and F5, and the menus' Save and Load; a
   save of the original's loads in Reluva, and Reluva's in the original.
9. **Travelling** from level to level, with the player's things where a
   level's parts link.
10. **The end credits** (`CM_SpaceStation/Endcredits`).

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| October 2026 | Windows, English | — | `unreal check` over the retail data: all 175 packages, every palette, texture, sound, mesh and script, all 74 maps; `unreal run -all` |
| October 2026 | Windows, English | — | Against a play-through recorded from the original (5 h 40 m, 960x720), shot for shot in cut scenes ([lighting.md](systems/lighting.md)) |
| November 2026 | Windows, English | — | Against a full playthrough's recording (all three characters, 9 h 27 min) ([research/playthrough.md](research/playthrough.md)) |
| 2026-12-24 | Windows, English | Linux | The game-files test: `release`, `points`, `scripts`, `levels`, `play`, `content`, `translation` and `translation-play` pass. `packages` and `bindings` differ from their records with the commit before T12 as well, its output the same byte for byte: their records are older than changes since, waiting for a review of a run with `RELUVA_GAMEDATA_UPDATE=1` |
| 2026-12-28 | Windows, English | Linux | After the second merge of main: `content`'s and `translation-play`'s screens differ from their records, drawn in 3D with main's maths, the same on every system (musl's, `common/maths.h`); the English as a pack still draws the game's own screen, the made-up pack another. Both records made again; `translation` as recorded |
