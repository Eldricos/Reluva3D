# Star Wars: Starfighter: testing

## Automated checks

| Test | What it checks |
|---|---|
| `starfighter.unit.controls` | The player's bindings made the game's keys, sticks and mouse, in flight and not in menus; which map is in force, on a made-up library |
| `starfighter.unit.detection` | An unknown release found by its files' names; other folders left alone |
| `starfighter.unit.host` | A made-up program and its libraries loaded in order and in their places, and run; leaving by `exit`; the registry's values |
| `starfighter.unit.import` | A made-up CD, its image and an install imported; a CD preferred to an install; a copy with files missing refused; another game's cabinet left alone |
| `starfighter.unit.models` | Made-up meshes, materials, animations and models, each version; damaged ones refused; a model put together and moved |
| `starfighter.unit.packfile` | Packfiles of both versions read, from the disk and memory, and damaged ones refused |
| `starfighter.unit.pages` | A made-up game's files found by name; every page of the data viewer drawn, and given every key |
| `starfighter.unit.picture` | The sizes for each setting; smoothing's averages; the world, the views, the menus and a movie made to fit, on made-up libraries |
| `starfighter.unit.player` | Made-up programs run on the player's thread: ending, failing, paused, stopped; the registry kept between runs |
| `starfighter.unit.texts` | Class files, missions, settings, catalogs and fonts, and damaged ones refused |
| `starfighter.engine` | A made-up image imported, recognised and verified; starting it, and an empty folder, says why it can't run |
| `starfighter.gamedata.*` | With the game's files: the release, every file against the release's MD5s, the three packfiles, every file in them and in `Streams` read to its end, an import, and the game played (below) |

The game-files steps take the install's folder from `RELUVA_STARFIGHTER`;
`import` also needs `RELUVA_STARFIGHTER_CD`, the folder with the CD or its
image. They skip without them.

The stand-ins the game needed are tested with the emulator
([windows.md](../../common/x86/windows.md#sources-and-checks)).

`starfighter.gamedata.play` runs the retail program as the launcher does,
without a window or sound, by `reluva-tool starfighter play`. It goes
through the logos and menus, names a new game, and flies in mission 1. There
it pauses by a mouse button bound to it, goes on by the pause menu, and is
stopped and let go on as when focus is lost. Its record is what happened
and the save files written. It takes a minute on the machine below, and
gives up after five.

### What the automated checks don't cover

How the ship handles, whether a mission can be won, and whether the sound
is right to the ear.

## A playthrough by hand

None yet. For phase 3 ([PLAN.md](PLAN.md#phases)), in Reluva's window:

- [ ] Import the CD and start the game; the logos and opening play with sound.
- [ ] Make a new game; the menus' music and clicks are right to the ear.
- [ ] Fly mission 1 to its end, by keyboard; then again by controller, and
  by mouse. Its music, effects and speech are heard.
- [ ] Lose focus in flight, and come back: the game and its sound go on.
  The same with Pause/Break, turned on in Game Settings.
- [ ] In *Game Controls*, move fire to another key and to a controller's
  trigger, and turn the nose's directions over; fly with them. The menus
  still work by keyboard and controller.
- [ ] Save, quit from the game's menu, start again, load, and go on into
  mission 2.

For phase 5, on a computer with a graphics card:

- [ ] Fly three missions at 1024 by 768, with *3D Drawn By* at *The GPU*;
  they're smooth, and look as with *The Processor*.
- [ ] Note the frames a second, which this prints every five seconds, with
  the graphics card's name. It goes through the menus into mission 1, on a
  slow machine too, by pressing A and Enter in turn:

```bash
reluva-tool starfighter host <game folder> -gpu -size 1024x768 -seconds 160 -write <folder> -keys "13:esc,17:esc,22:esc,26:enter,31:enter,36:enter,41:enter,43:a,46:enter,48:a,51:enter,53:a,56:enter,58:a,61:enter,63:a,66:enter,68:a,71:enter,73:a,76:enter,78:a,81:enter,83:a,86:enter,88:a,91:enter,93:a,96:enter,98:a,101:enter,106:enter,111:enter,116:enter,121:enter"
```

For phase 7, on a computer with a graphics card:

- [ ] Fly three missions with *Resolution* at 1440x1080, *Widescreen* at 16:9
  and *Anti-aliasing* at *2x2*. Nothing appears or vanishes at the sides;
  marks stay on their targets; the instruments are round.
- [ ] A movie, a scene, the briefing, the pause menu and a mission's end fill
  the screen or have black beside them.

In `reluva-viewer`:

- [ ] Go through every page with Tab; play a sound, a line of speech and a
  movie, and hear them.
- [ ] Turn a model and play its animation; it's smooth.

### Running the program without a window

This starts a game, names it `AB`, and goes into mission 1, with a picture
every two seconds. The times are for a machine like the one below; a slower
one needs later keys.

```bash
reluva-tool starfighter host <game folder> -seconds 62 -shots <folder> -write <folder> -keys "9:esc,12:esc,15:enter,21:enter,23.5:enter,26:enter,28.5:a,29.5:b,31:enter,35:enter,39:enter,43:enter,47:enter,51:enter,55:enter"
```

A second run with the same `-write` folder finds the save.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English (US) 1.0 | Linux, no window | The import from the CD's image, recognised and verified, by `reluva-tool` ([game-files.md](systems/game-files.md#sources-and-checks)); not from the launcher's window |
| December 2026 | English (US) 1.0 | Linux, no window or loudspeaker | The trial outside the repository ([PLAN.md](PLAN.md#the-gate)) |
| December 2026 | English (US) 1.0 | Linux, no window or loudspeaker | `reluva-tool starfighter host`: menus, a save and its reload, mission 1's start and flight, leaving ([running.md](systems/running.md#sources-and-checks)) |
| December 2026 | English (US) 1.0 | Linux, a made-up display, no loudspeaker | Reluva itself, by scripted keys and mouse ([running.md](systems/running.md#sources-and-checks)) |
| December 2026 | English (US) 1.0 | Linux, no window or loudspeaker | Every file read, and pages of the data viewer drawn and looked at, by `reluva-tool starfighter read` and `page`; its own window opened on a made-up display, no keys pressed |
| December 2026 | English (US) 1.0 | Linux, no window, Mesa's software Vulkan | The GPU's drawing at 1024 by 768 by `reluva-tool starfighter host -gpu`, in the menus and missions, looked at and compared with the processor's ([running.md](systems/running.md#sources-and-checks)) |
| December 2026 | English (US) 1.0 | Linux, no window; and a made-up display; no loudspeaker | Controls changed and used, and pausing, by `reluva-tool starfighter play` and in Reluva's window ([controls.md](systems/controls.md#sources-and-checks)) |
| December 2026 | English (US) 1.0 | Linux, no window or loudspeaker | Widescreen, a larger picture and smoothing in missions `r01`, `n08` and `r23`, by `reluva-tool starfighter host` ([graphics.md](systems/graphics.md#sources-and-checks)) |
