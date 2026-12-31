# Rogue Squadron 3D: testing

## Automated checks

| Test | What it checks |
|---|---|
| `factor5.unit.detection` | An install recognised and verified, data files cut short found, and the CD's files found in an install, beside it and by its setting |
| `factor5.unit.host` | The machine the program runs on: its drives, the CD's label, the save folder, the registry kept, the libraries that answer it, and what's said when it can't be started |
| `factor5.unit.import` | Imported from a copy of the CD, from its image, from the folder it's in, and from an install; what's made compared file by file |
| `factor5.unit.player` | The menus' pointer brought to the player's, movement the game loses given again, and what the player's told when the game stops |
| `factor5.engine` | A made-up CD's image imported, recognised, complete and verified |

There's no game-files test yet ([PLAN.md](PLAN.md#phases)).

## A playthrough by hand

Nobody has done this yet:

1. Start with no saves. Make a pilot by mouse alone: *create*, a name,
   Enter, *start*.
2. Fly *Ambush at Mos Eisley* three times: by keyboard, by mouse and by
   controller. With nothing touched the ship flies level. Check steering
   each way, firing, the secondary weapon and the brake.
3. Listen throughout: the opening, the menus, the music in flight, the
   speech, the guns.
4. Press Escape in flight, and go on from its menu. Pause and go on with
   the launcher's pause. Switch to another window and back.
5. Finish the mission. Note its medals.
6. Quit from the game's roster, start again, and check that the pilot, the
   medals and the second mission are there. Fly it.
7. Close the window in flight, and check the pilot is still there.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English 1.3 | Linux, no sound or window | The trial outside the repository ([PLAN.md](PLAN.md#the-gate)) |
| December 2026 | English 1.3 | Linux, no window | With `reluva-tool import`, from the CD's image, from the folder it's in and from an install with the image added: every file the game has in a retail install made, byte for byte (the installer's, the registration's and the website's programs left out), and the CD's two bundles. What was made is recognised as 1.3, its files verified, and its icon found; the same with two files cut short and one deleted names those three |
| December 2026 | English 1.3 | Linux, no sound or window | `reluva-tool factor5 host` on that import: the opening, the front end, a pilot made and loaded by the next run, and four minutes of the first mission ([systems/hosting.md](systems/hosting.md#in-reluva)) |
| December 2026 | English 1.3 | Linux, in a window on a virtual display, no loudspeaker | `reluva` and `reluva-tool factor5 play`: pilots made; the menus by mouse; the first mission steered by keyboard, mouse and controller, paused, gone on with and aborted; a setting changed and kept; left from flight, from the menus and by *Quit* |
