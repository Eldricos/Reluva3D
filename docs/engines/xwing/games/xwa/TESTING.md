# X-Wing Alliance: testing

## Automated checks

| Test | What it checks |
|---|---|
| `xwing.unit.detection` | An install recognised and verified; the CDs told apart, and found in an install, beside it and by its settings |
| `xwing.unit.import` | Imported from copies of the CDs, from their images, from a folder of both images, and from an install; what's made compared file by file |
| `xwing.unit.flight_stick` | The game's joystick from a controller, the mouse and the arrow keys |
| `xwing.unit.formats` | Pictures, fonts, text, subtitles and music's map read from files made in the test, whole and cut short |
| `xwing.unit.missions`, `xwing.unit.models` | The same for a mission, a skirmish and a model |
| `xwing.engine` | Made-up CDs' images imported, recognised and complete; the engine started on an install whose program isn't one, and on one without CD 2 |
| `common.unit.drives`, `common.unit.windows` | The calls added to the emulator for the game: `_hread`, `GlobalReAlloc`, `ShowWindowAsync`, `CreateDCA`, `SetTextCharacterExtra`, a timed vertical blank |

With the game's own files, `RELUVA_XWA` naming an import
([DEVELOPMENT.md](../../../../DEVELOPMENT.md#engine-tests)):

| Test | What it checks |
|---|---|
| `xwing.gamedata.release` | The release recognised |
| `xwing.gamedata.formats` | Every file of the kinds Reluva reads, in the install and on the CDs, decoded: how many, and a checksum of each kind |
| `xwing.gamedata.movies` | Every frame and all the sound of the 24 movies decoded, a checksum each |

None of them runs the game's program yet ([PLAN.md](PLAN.md#phases)).

## A playthrough by hand

None yet. What to look for, in Reluva's window:

1. *Import Game...* with both CDs or their images, then *Play*: the
   opening movies, seen and heard.
2. Make a pilot, and fly the prologue's missions with a controller, then
   with the mouse: steering, fire, roll, the throttle's keys, and speech.
3. Pause (Pause/Break) and leave the window in flight: the ship, the
   sound and the keys held all stop, and go on where they were.
4. Leave from the menus, start again: the pilot and the campaign's place
   are kept.
5. Go on into battle 1: its speech and movies come from CD 2, and the
   game never asks for a disc.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English 1.0 | Linux, no sound or window | The trial outside the repository ([PLAN.md](PLAN.md#the-gate)) |
| December 2026 | English 1.0 | Linux | Imported from both CDs' images: every file the game has in a retail install made, byte for byte (the installer's and the launcher's own left out), and every file of the CDs' `WAVE/` and `MOVIES/` |
| December 2026 | English 1.0 | Linux, no window | `reluva-tool xwing host` on that import: the front end, the campaign's first mission and a skirmish, 50 seconds each ([systems/hosting.md](systems/hosting.md#in-reluva)) |
| December 2026 | English 1.0 | Linux, no window | `reluva-tool xwing play`: the opening movies with sound, a pilot made and found again, the first mission by mouse, a skirmish by arrow keys, a pause, leaving from the menus and in flight |
| December 2026 | English 1.0 | Linux, a virtual display, no sound | Reluva's own window, by mouse and keyboard: a pilot's first mission launched, steered and fired in, and the game's menu in flight |
| December 2026 | English 1.0 | Linux, no window | Every file of the kinds in `formats/` read, and a page of each kind in the data viewer looked at |
