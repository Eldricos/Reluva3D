# Star Trek: Starfleet Academy: testing

## Automated checks

### Unit tests

`tests/engines/stacademy/unit/`, a file per topic, each a suite
`stacademy.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `stacademy.unit.commands` | A made-up program that takes commands as the game does: Reluva's run once each, held ones when due, its own keys for them stopped, a menu's keys, a saved game continued in place of the first main menu; and the launcher's bindings through to it |
| `stacademy.unit.controls` | Key files read, changed and written; what the Keyboard page refuses; every action's default; keeping them in step with the launcher's |
| `stacademy.unit.detection` | Recognising the game, which CDs are missing, and Verify Game Files naming what's missing or damaged |
| `stacademy.unit.formats` | Each reader on files made there, whole and cut short, and an object put together from its scene, model and picture |
| `stacademy.unit.import` | Importing it from images side by side, copies added one at a time, an install with the CDs copied together, and an import |
| `stacademy.unit.host` | A made-up program run: the CD it asks for put in, one that's missing asked for, the settings file made once, a program that isn't the game's refused, a network game known by its open socket, and the engine started and ended as the launcher does, with either program by its setting |
| `stacademy.unit.saves` | A saved game whole and cut short, and which are listed |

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

- `controls` checks that the launcher's default keys are `default.kbf`'s, and
  plays `data/controls.txt`: on the first mission's bridge, red alert by a
  controller's button, zoom and a turn by other keys, and the alert menu by
  the mouse. Four pictures have to be the same each time.
- `continue` plays `data/new-save.txt`, a new game that saves itself, puts
  that save in slot 1 and continues it past the films and the main menu.
- `missions1` and `missions2` play `data/mission.txt` for each of the 22
  missions, from the Missions page past the briefing: two pictures each, the
  bridge and where its first warp leads, have to be the same each time. Each
  takes under a minute on four processors.
- `network` hosts a Neo Anarchy game with nobody else there: its packets, the
  players' list and a message typed on the bridge have to be the same each
  time. Then two copies play for a few seconds in real time, one hosting and
  the other joining, and each has to hear of the other's ship. It takes about
  a minute, and uses the addresses 127.0.0.21 to 127.0.0.24, which macOS
  doesn't have unless they're added.

Other scripts can be played the same way
([running.md](systems/running.md#scripted-runs)).

### What the automated checks don't cover

Whether each mission can be won, the story between them, how it sounds, and
playing in real time in a window.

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
9. **Game Controls.** Turn Left on another key: it turns, and the keypad's 4
   doesn't. Red Alert on a controller's button. Then synchronization on, there: the Keyboard page shows the key, and one changed there is in Game Controls
   after leaving.
10. **Continue Game.** The Save Game page with the last save loaded; its
    *Continue* goes on with the story.
11. **The whole story,** from New Game to the credits: each mission won or
    lost as the game means it to, its debriefing, and the scenes after it.
    [missions.md](systems/missions.md#the-storys-nodes) lists them, and how
    to start at any of them.
12. **Network play,** between two computers on one local network: a Neo
    Anarchy game started on one is listed on the other; both ships are seen,
    move smoothly and can be destroyed; messages (Enter) arrive; Pause/Break
    does nothing; one leaves and the other is told.
13. **Leaving.** Quit from the game's menu; the window closed, and Ctrl+F5,
   ask first.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English 1.00 | Linux | The five images imported with `reluva-tool import`; every file compared with the images', and with an install's. Not tried in the launcher |
| December 2026 | English 1.00 | Linux | By script, `sfa.exe`: the opening films, every menu, a new game to the first mission's bridge, warp, red alert, turning, firing, damage; Exit Mission; saving and loading; films from CDs 2, 3 and 5 reached by an altered save; a joystick calibrated and flown with. In Reluva's window on a virtual display, by simulated mouse and keyboard, in real time: from the launcher's Start to the first mission's bridge and turning there; Pause/Break; Ctrl+F5, and the game's own Quit, back to the launcher. No mission's end, and nothing heard by a person |
| December 2026 | English 1.00 | Linux | By script, `sfa.exe`, with the mines and their controllers brought in front of the ship by altering the program's memory: the first mission won, every objective, its debriefing, the Save Game menu and the start of the next film, from CD 2; and, in another run, lost with the ship, back to the same menu. Not in the window, and nothing heard by a person |
| December 2026 | English 1.00 | Linux | By script, `sfad3d.exe`: the opening films, menus, Settings, loading a game `sfa.exe` saved, and the first mission to its minefield: warp, turning, red alert and phasers, compared with `sfa.exe`. In Reluva's window on a virtual display, by the setting, to the first mission's bridge. No mission's end with it, and nothing heard by a person |
| December 2026 | English 1.00 | Linux | By script, both programs: the first mission's bridge with commands on other keys, a controller and the mouse. In Reluva's window on a virtual display, by simulated mouse and keyboard: keys changed in the launcher seen on the game's Keyboard page and used; one changed there brought back; pausing with a key held; **Continue Game** from the launcher to the Save Game page. Nothing by a person |
| December 2026 | English 1.00 | Linux | By script, two and three copies on one machine, both programs: every kind of network game started and joined, a fight to a ship's destruction, messages, leaving; one copy in the window on a virtual display, the two as machines of their own on a virtual network ([network.md](systems/network.md#sources-and-checks)). Not between two real computers, and nothing by a person |
| December 2026 | English 1.00 | Linux | By script: every node of the story and every mission started, the missions with both programs; each mission played for some minutes with `sfa.exe` by a program that uses its keys ([missions.md](systems/missions.md#sources-and-checks)). Nothing by a person |
| December 2026 | English 1.00, beside 1.20 | Linux | By script, against recordings of the original: 245 films' pictures and sound, the first mission's opening, and every mission's opening to its first system ([missions.md](systems/missions.md#beside-a-recording)). Nothing by a person |
