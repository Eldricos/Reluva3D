# Star Trek: Starfleet Academy: testing

## Automated checks

### Unit tests

`tests/engines/stacademy/unit/`, a file per topic, each a suite
`stacademy.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `stacademy.unit.detection` | Recognising the game, which CDs are missing, and Verify Game Files naming what's missing or damaged |
| `stacademy.unit.formats` | Each reader on files made there, whole and cut short, and an object put together from its scene, model and picture |
| `stacademy.unit.import` | Importing it from images side by side, copies added one at a time, an install with the CDs copied together, and an import |
| `stacademy.unit.host` | A made-up program run: the CD it asks for put in, one that's missing asked for, the settings file made once, a program that isn't the game's refused, and the engine started and ended as the launcher does, with either program by its setting |

The sounds' and films' decoders are shared: `common.unit.interplay`.

### The basic engine test

`stacademy.engine` (`tests/engines/stacademy/engine.cpp`), without the
game's files: made-up CDs imported, recognised and verified, against its
record (`data/engine-record.txt`).

### The game-files test

```sh
RELUVA_STACADEMY=/path/to/import ctest --test-dir build -R '^stacademy\.gamedata' --output-on-failure
```

Its steps, on an import made from the five CDs:

- `release` recognises it, and checks its list of files and that each is
  whole.
- `files` reads every file in it with its reader (`reluva-tool stacademy
  check`): none may fail, and the counts and sums of what was decoded have
  to be the same. It takes about 20 seconds on four processors.
- `viewer` draws each of the data viewer's pages.
- `run` plays `data/new-game.txt` with `reluva-tool stacademy run`: past
  the opening films, the main menu, a new game's first film and the Save
  Game menu. The files opened, when, and three pictures have to be the
  same each time.

- `direct3d` plays `data/direct3d.txt` with `sfad3d.exe`: a new game to the
  first mission's bridge, the starbase ahead with its textures. The files
  opened, when, and that picture have to be the same each time.

Other scripts can be played the same way
([running.md](systems/running.md#scripted-runs)).

### What the automated checks don't cover

The missions, the story past its first film, how it sounds, and playing in
real time in a window.

## A playthrough by hand

From the launcher, with sound. Tick what was seen in
[Last checked](#last-checked).

1. **Start.** The three opening films play with sound; Escape skips each.
2. **Menus.** The pointer follows the mouse and reaches every corner. In
   Settings, *Subtitles* (Audio) and a key (Keyboard) stay set after
   leaving the game and starting it again.
3. **New Game.** The films and their choices, the Save Game menu, the
   briefing, the choice of ship.
4. **The first mission.** `Shift`+`W` warps; `a` then `r` is red alert; keypad
   `+` targets the nearest mine; `Alt` fires phasers, `Ctrl` torpedoes; the keypad
   turns. Follow the instructor's messages to the mission's end, and
   watch what follows it. The mine controllers have to be slowed with
   disabling phasers (`f`); the second is then towed (`g` for green alert,
   keypad `0` to target what's ahead, `t`). At the starbase, `h` hails it.
5. **Saving.** Save from the Save Game menu, leave, start again and load.
6. **A CD change.** The first film of a mission from another CD (the
   fifth mission is on CD 2) plays without a CD being asked for.
7. **A controller.** Settings, Controls: *Use Joystick*, calibrated, then
   flown with.
8. **Direct3D.** *3D Drawing* set to *Direct3D* in the launcher: the menus,
   a game saved without it loaded, and a mission, its ships textured.
9. **Leaving.** Quit from the game's menu; the window closed, and Ctrl+F5,
   ask first.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English 1.00 | Linux | The five images imported with `reluva-tool import`; every file compared with the images', and with an install's. Not tried in the launcher |
| December 2026 | English 1.00 | Linux | By script, `sfa.exe`: the opening films, every menu, a new game to the first mission's bridge, warp, red alert, turning, firing, damage; Exit Mission; saving and loading; films from CDs 2, 3 and 5 reached by an altered save; a joystick calibrated and flown with. In Reluva's window on a virtual display, by simulated mouse and keyboard, in real time: from the launcher's Start to the first mission's bridge and turning there; Pause/Break; Ctrl+F5, and the game's own Quit, back to the launcher. No mission's end, and nothing heard by a person |
| December 2026 | English 1.00 | Linux | By script, `sfa.exe`, with the mines and their controllers brought in front of the ship by altering the program's memory: the first mission won, every objective, its debriefing, the Save Game menu and the start of the next film, from CD 2; and, in another run, lost with the ship, back to the same menu. Not in the window, and nothing heard by a person |
| December 2026 | English 1.00 | Linux | By script, `sfad3d.exe`: the opening films, menus, Settings, loading a game `sfa.exe` saved, and the first mission to its minefield: warp, turning, red alert and phasers, compared with `sfa.exe`. In Reluva's window on a virtual display, by the setting, to the first mission's bridge. No mission's end with it, and nothing heard by a person |
