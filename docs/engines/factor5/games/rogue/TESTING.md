# Rogue Squadron 3D: testing

## Automated checks

| Test | What it checks |
|---|---|
| `factor5.unit.archives` | The two containers read, and refused when damaged; each file's kind told by its name |
| `factor5.unit.controls` | The controls set in the launcher, worked by a made-up pilot's keys, buttons and axes, in flight alone |
| `factor5.unit.detection` | An install recognised and verified, data files cut short found, and the CD's files found in an install, beside it and by its setting |
| `factor5.unit.forces` | The force feedback effects' file, and the library that makes them on DirectInput's device |
| `factor5.unit.formats` | Each format's reader, on files built in the test, whole, cut short and damaged |
| `factor5.unit.host` | The machine the program runs on: its drives, the CD's label, the save folder, the registry kept, the libraries that answer it, and what's said when it can't be started |
| `factor5.unit.import` | Imported from a copy of the CD, from its image, from the folder it's in, and from an install; what's made compared file by file |
| `factor5.unit.picture` | The frames in the window: in software, on a made-up graphics card at its size and smoothing, without one, and the menus in the middle of a wide window; the mouse's place in each |
| `factor5.unit.player` | The menus' pointer brought to the player's, movement the game loses given again, what the player's told when the game stops, and the frame rates offered |
| `factor5.unit.widescreen` | What's changed for a wider screen, in memory holding those numbers alone, and another program left as it is |
| `factor5.engine` | A made-up CD's image imported, recognised, complete and verified |

The game-files tests run with the game's own files, when `RELUVA_ROGUE`
names an install or the launcher has one
([DEVELOPMENT.md](../../../../DEVELOPMENT.md)):

| Test | What it checks |
|---|---|
| `factor5.gamedata.release` | The release recognised |
| `factor5.gamedata.formats` | Every file of the kinds Reluva reads decoded, the same as recorded; the others counted |
| `factor5.gamedata.mission` | The program played from empty saves: a pilot made, and in a second run the first mission begun and left by its menu |
| `factor5.gamedata.controls` | The same with *Menu* on Q in the launcher |

The last two take two minutes each, by the clock, and need a machine fast
enough to play the game.

## A playthrough by hand

Nobody has done this yet:

1. Start with no saves. Make a pilot by mouse alone: *create*, a name,
   Enter, *start*.
2. Fly *Ambush at Mos Eisley* three times: by keyboard, by mouse and by
   controller. With nothing touched the ship flies level. Check steering
   each way, firing, the secondary weapon and the brake.
3. Listen throughout: the opening, the menus, the music in flight, the
   speech, the guns.
4. In *Game Controls*, put *Fire Primary* on another key, *Turn Left* and
   *Turn Right* on the right stick, and *Menu* on a controller's button.
   Fly with them, and use the menu in flight. Reset them.
5. Press Escape in flight, and go on from its menu. Pause and go on with
   the launcher's pause. Switch to another window and back.
6. Finish the mission. Note its medals.
7. Quit from the game's roster, start again, and check that the pilot, the
   medals and the second mission are there. Fly it.
8. Close the window in flight, and check the pilot is still there.
9. In the launcher's options, put the 3D on the graphics card at 2x, 4x
   anti-aliasing, and widescreen as your screen is. Fly the first two
   missions, from each view. Look for gauges out of place, ground missing
   at the sides, and craft that appear late there.
10. Fly the first mission at 30 frames a second and at 144 (or your
    screen's most), and check that the ship and the enemies are as fast.
11. With a pad that rumbles and a new pilot, fire the guns, touch the
    ground, let an enemy hit you and crash: each should be felt, and end.
    Pause in the middle of one. Try the secondary weapon, the tow cable
    and a wheel if you have one.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English 1.3 | Linux, no sound or window | The trial outside the repository ([PLAN.md](PLAN.md#the-gate)) |
| December 2026 | English 1.3 | Linux, no window | With `reluva-tool import`, from the CD's image, from the folder it's in and from an install with the image added: every file the game has in a retail install made, byte for byte (the installer's, the registration's and the website's programs left out), and the CD's two bundles. What was made is recognised as 1.3, its files verified, and its icon found; the same with two files cut short and one deleted names those three |
| December 2026 | English 1.3 | Linux, no sound or window | `reluva-tool factor5 host` on that import: the opening, the front end, a pilot made and loaded by the next run, and four minutes of the first mission ([systems/hosting.md](systems/hosting.md#in-reluva)) |
| December 2026 | English 1.3 | Linux, in a window on a virtual display, no loudspeaker | `reluva` and `reluva-tool factor5 play`: pilots made; the menus by mouse; the first mission steered by keyboard, mouse and controller, paused, gone on with and aborted; a setting changed and kept; left from flight, from the menus and by *Quit* |
| December 2026 | English 1.3 | Linux, no sound | `reluva-tool factor5 formats`: 940 files read, none failed, 71 of kinds not read; the data viewer's pages looked at as pictures, and the speech compared with libsndfile's ([speech.md](formats/speech.md#sources-and-checks)) |
| December 2026 | English 1.3 | Linux, no sound or window | `reluva-tool factor5 play`: every view, the turns and the climb in the first mission; controls set in the launcher ([controls.md](systems/controls.md#sources-and-checks)); the mission aborted, and gone back from its score to the choice of level |
| December 2026 | English 1.3 | Linux, in a window on a virtual display, no graphics card (llvmpipe) | `reluva`, into the first mission and its menu: on the graphics card at 2x with 4x anti-aliasing, 16:9 and 120 frames a second; at 1x, 21:9 and 60; in software, 16:10 and 30. `reluva-tool factor5 host`: software's drawing and the card's compared, the larger modes wide, and one flight at six frame rates ([widescreen.md](systems/widescreen.md)) |
| December 2026 | English 1.3 | Linux, no window or controller | `reluva-tool factor5 host -forces` and `factor5 play`: a new pilot with force feedback on, and what the guns, the ground and a crash give ([force-feedback.md](systems/force-feedback.md#sources-and-checks)) |
