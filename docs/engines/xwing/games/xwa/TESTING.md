# X-Wing Alliance: testing

## Automated checks

| Test | What it checks |
|---|---|
| `xwing.unit.detection` | An install recognised, and verified whole and damaged; the CDs told apart, and found in an install, beside it and by its settings |
| `xwing.unit.import` | Imported from copies of the CDs, from their images, from a folder of both images, and from an install; what's made compared file by file |
| `xwing.unit.flight_stick` | The game's joystick from a controller, the mouse and the arrow keys |
| `xwing.unit.flight_controls` | The controls changed in the launcher: keys, with Shift and Alt; mouse and controller; steering; nothing taken out of flight |
| `xwing.unit.widescreen` | How wide each choice of widescreen is, at each of the game's sizes |
| `common.unit.scene_gpu` | What the graphics card is given to draw: places, depth, and the game's panels |
| `xwing.unit.formats` | Pictures, fonts, text, subtitles and music's map read from files made in the test, whole and cut short |
| `xwing.unit.missions`, `xwing.unit.models` | The same for a mission, a skirmish and a model |
| `xwing.engine` | Made-up CDs' images imported, recognised and complete; the engine started on an install whose program isn't one, and on one without CD 2 |
| `common.unit.drives`, `common.unit.windows` | The calls added to the emulator for the game: `_hread`, `GlobalReAlloc`, `ShowWindowAsync`, `CreateDCA`, `SetTextCharacterExtra`, a timed vertical blank, DirectPlay 4 and its lobby (`directplay 4`), DirectInput's forces (`force feedback`) |

With the game's own files, `RELUVA_XWA` naming an import
([DEVELOPMENT.md](../../../../DEVELOPMENT.md#engine-tests)):

| Test | What it checks |
|---|---|
| `xwing.gamedata.release` | The release recognised, and *Verify Game Files* finding every file whole |
| `xwing.gamedata.formats` | Every file of the kinds Reluva reads, in the install and on the CDs, decoded: how many, and a checksum of each kind |
| `xwing.gamedata.movies` | Every frame and all the sound of the 24 movies decoded, a checksum each |
| `xwing.gamedata.mission` | The game's own program run for 40 seconds: a pilot made, and the campaign's first mission launched and flown; the files it loaded for it |
| `xwing.gamedata.skirmish` | The same for a skirmish |

The last two go by the machine's clock, each click at its second, so a
machine too slow to be at the right screen by then fails them.

### The launcher's checklist

Each item of [the checklist](../../../../launcher-integration.md#checklist),
where it stands for this game:

| Item | State |
|---|---|
| Game details, icon, name and window title, several games, documents | Done; the tests that list every game cover them |
| Import, Discs Needed | Done (`xwing.unit.import`, `xwing.engine`) |
| Missing content | Doesn't apply: nothing optional is left on the CDs |
| Verify Game Files | The two programs by size and hash; every model, picture, sky and mission the game's lists name is there; every file Reluva reads opens, on the CDs' copies in the install too. The speech, 10,937 sounds with the effects, only by its length |
| Saves and backups | All the game writes goes to the save folder |
| Remapping controls, joystick events | Done ([systems/controls.md](systems/controls.md#changing-the-controls)) |
| The game's own controls | *Limited*: its *Game Controller Options* set what a joystick's buttons do |
| Options | *Opening Movies*, *Fly with the Mouse*, *3D Drawing* with its size and smoothing, *Widescreen*. The game's own screens set the rest: detail, sound, difficulty |
| Players and driving devices | One player to a copy, no driving devices; others join over the network |
| Continue Game | Not offered, with the reason: a pilot is chosen in the game's own menu |
| Manual pause, pause on losing focus | Done: the program and its clock stop; not in a multiplayer game |
| Frame rate | Not offered, with the reason: the game paces itself |
| Display, mouse, sound and screenshots | The window follows the game's modes, the pointer is free outside flight, the master volume applies |

Left for a person: each control with a real controller, the pointer and
sound by hand, and play statistics after a session.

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
6. Two machines: one hosts a skirmish, the other joins by its address
   and by its name; both fly it to its end.
7. A pad with rumble, *Force Feedback* on in the game's options: being
   hit, firing and going into hyperspace are felt, and stop when paused.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English 1.0 | Linux, no sound or window | The trial outside the repository ([PLAN.md](PLAN.md#the-gate)) |
| December 2026 | English 1.0 | Linux | Imported from both CDs' images: every file the game has in a retail install made, byte for byte (the installer's and the launcher's own left out), and every file of the CDs' `WAVE/` and `MOVIES/` |
| December 2026 | English 1.0 | Linux, no window | `reluva-tool xwing host` on that import: the front end, the campaign's first mission and a skirmish, 50 seconds each ([systems/hosting.md](systems/hosting.md#in-reluva)) |
| December 2026 | English 1.0 | Linux, no window | `reluva-tool xwing play`: the opening movies with sound, a pilot made and found again, the first mission by mouse, a skirmish by arrow keys, a pause, leaving from the menus and in flight |
| December 2026 | English 1.0 | Linux, a virtual display, no sound | Reluva's own window, by mouse and keyboard: a pilot's first mission launched, steered and fired in, and the game's menu in flight |
| December 2026 | English 1.0 | Linux, no window | `reluva-tool xwing play` with controls changed: the next target, firing, steering and the external camera by other keys, the target's own key then doing nothing, and no opening movies |
| December 2026 | English 1.0 | Linux, no window | Every file of the kinds in `formats/` read, and a page of each kind in the data viewer looked at |
| December 2026 | English 1.0 | Linux, a virtual display, the graphics card's work done by the processor (llvmpipe) | `reluva-tool xwing play -gpu`: the menus and the first mission's hangar and launch at one to four times the size, smoothed and not, at 4:3, 16:9, 16:10 and 21:9, and a skirmish at 16:9; with no driver, the game's own renderer |
| December 2026 | English 1.0 | Linux, no window | Two copies by `reluva-tool xwing play -net`: one hosted, the other joined, and both flew a skirmish of a minute to the same scores ([systems/multiplayer.md](systems/multiplayer.md#sources-and-checks)) |
