# Evil Under the Sun: testing

The game is playable from a new game to the credits; each phase of
[PLAN.md](PLAN.md) added its tests here.

## Automated checks

### Unit tests

- **`awe.unit.attwn`** (detection): made-up files are recognised as this
  game, playable, with Granny 2.7's arithmetic and the 1024×768
  frame.
- **`awe.unit.formats`** (`ac3`): an `.ac3` scene made in the test,
  its long scripts and new fields, read whole, and by its file's name.
- **`awe.unit.formats`**: Granny 2.7's magic, `D4Constant32f`, the
  `D3I1` formats, identity curves with no dimension, the quaternions'
  sum rounded as 2.7 does it (values where it differs from 2.6's), a
  curve played on past its last knot.
- **`awe.unit.euts`**: where its rules differ from Orient Express's, on
  tables and states made in the test: the dialogue tables without an
  Act column, the manager's two players, goodbyes and `interrupt`, the
  act 8 finale, the speakers' colours (movie subtitles too), the `talk`
  and act conditions, the night lights, the saves' act row, `shuffle`.
- **`awe.unit.characters`**: the gesture and talking idle eases, and the
  layers over the body summed over fifteen slots, against Orient
  Express's.

### The basic engine test

`awe.engine` (`tests/engines/awe/engine.cpp`), after the other two
games', makes a small install of this game's kind, without any of its
files: stand-ins for `euts.exe` and `granny2.dll`, `acts.txt` of one act
by number, the main menu's `menu.main_01.ac3` with its `playgameover`,
and two `.ac3` scenes of a place, their scripts 512 characters long. It
finds the game as the launcher does (the unknown release's entry), then
plays it at 1024 by 768, in the engine and in the data viewer: Play,
act 1's first scene, a click that sets a tag and goes on, a quick save
(`quick.ac3`, read back in this game's layout). Its lines in
`tests/engines/awe/data/engine-record.txt` start `euts.`.

### The game-files test: with your own copy of the game

As Orient Express's ([../motoe/TESTING.md](../motoe/TESTING.md)), from
the same script (`tests/engines/awe/gamedata.cmake`), with `RELUVA_EUTS`
naming the folder that holds `euts.exe`:

    RELUVA_EUTS=/path/to/euts ctest --test-dir build -R awe.euts.gamedata

| Step | What it runs |
|---|---|
| `awe.euts.gamedata.release` | What the game is (`detect`) |
| `awe.euts.gamedata.files` | Every file read (`awe files-check`) |
| `awe.euts.gamedata.scripts` | Every script's commands counted, and the verbs Reluva doesn't know (`awe script-check`) |
| `awe.euts.gamedata.route-search` | A way from a new game to the credits, searched for once (`awe game-run -solve -mouse -characters`): 1,639 actions, in about 75 minutes |
| `awe.euts.gamedata.route` | The whole game by it, four ways (`awe game-check -quick`): by the mouse with sound, by the hand alone, saved and loaded after every action, and wandering off it |
| `awe.euts.gamedata.resume` | The launcher's Continue Game: a save made 40 actions into the route, the game started from it as the launcher starts it (`awe page-shot ... resume:`) |
| `awe.euts.gamedata.import` | The game imported from its three CDs (`import`, with `RELUVA_EUTS_CDS` naming a folder that holds them, each in a folder of its own), each file compared with the installed game's; skipped without it |

The records are in `tests/engines/awe/data/gamedata/euts-english/`. As
Orient Express's, the route is kept in the build
(`gamedata/awe.euts/route.txt`), as it names the game's files; the record
holds its checksum. It is searched for by the mouse alone, so every
click and use is where the game's pick finds it. Played with sound, the
last click of act 7 takes about 18 minutes of game time: the cave scene
and act 8's summation, as long as in a longplay of the original.

### Against a longplay of the original

A longplay of the English release, one file per act (a prologue, acts
1 to 7, an epilogue; 960 by 720), was set against the route.

- **The movies.** Every movie was fingerprinted with `ffmpeg`, two frames
  a second at 16 by 12 in grey, and so was the footage. Each movie was
  then found where its frames correlate best. 52 of the 54 movies are in
  the footage, almost all scoring 0.95 to 1.00. The route plays every one
  of them, in the same acts. Four aren't in the footage, and the route
  doesn't play them either: `thesuspects` and `thechasecontinues` (only the
  main menu's gallery has them), `emilyrows` and `establishingshot01`
  (nothing plays them). The order inside an act differs only where the
  player chooses the order.
  - Where the counts differ, the route did something optional the
    player didn't: darts in act 2 (`dartboard`, a general comment), and
    the tower's binoculars again in act 6 (`periscope01`, `Hotel.Tower_02`).
  - Where they agree: `bathtub` twice in act 2, and `poirottests` seven times
    running in act 5.
- **The clock.** `-play -times` gives the game's clock at every action,
  the skipped movies counted at their length. With sound, the player has
  the flat at 9:36 after the logos (the notebook opened at 9:41), where
  the footage opens the book at 9:40. Each act takes the route 1.4 to 2
  times as long as the footage: the search goes everywhere a player
  needn't.

### What the automated checks don't cover

What the game-files steps don't run, with your copy by hand, as phase 1
did:

    reluva-tool awe files-check <game> -gr2 -curves -textures
    reluva-tool awe files-check <game> -oodle
    reluva-tool awe files-check <game> -bik
    reluva-tool awe files-check <game> -sound
    reluva-tool awe files-check <game> -text
    reluva-tool awe files-check <game> -ac2
    reluva-tool awe script-check <game>
    reluva-tool awe path-check <game> -all
    reluva-tool awe bink-check <game> <movie.bik>... -frames 12
    reluva-tool import <first CD> <dest> -patch <second CD> -patch <third CD>

The results phase 1 had are in [PLAN.md](PLAN.md#phases).

## A playthrough by hand

Things to try in a real window, on real hardware, that the checks don't
or can't. Note the act and scene for anything that looks or sounds
wrong, and if possible compare with the same moment of the longplay.
None of it has been played by a person yet; what a virtual display can
show is in [Last checked](#last-checked).

### Throughout

- [ ] The window: the 1024 by 768 picture keeps its shape at your window
      or screen size.
- [ ] Sound: music, effects and voices; their volume sliders work;
      nothing crackles or stops.
- [ ] Frame rate: walking and the sea stay smooth.
- [ ] The drop-down along the top: it comes down at the top edge, its
      slots open the inventory, notebook, scrapbook and the other
      windows, the stopwatch counts.
- [ ] The cursor: the verb over hotspots, doors and people; an item in
      hand.
- [ ] Keys: Escape and P the in-game menu, S the save screen, L the load
      screen, none of them with Ctrl held; I the inventory; F2 saves,
      F3 loads the quick save.

### Options, saving and loading

- [ ] Each option changes at once and is kept after quitting.
- [ ] Save in each act, mid-conversation and on a puzzle screen, then
      load: the scene, items, characters and music come back.
- [ ] A save's slot: its name, date and the 256 by 192 picture.
- [x] Load a save made by the original game, if you have one.

### Off the route

- [ ] Use items on the wrong things and people; combine the wrong items.
- [ ] The Finger of Suspicion with the wrong cards; the chemist's tests
      with the wrong tubes; the puzzles answered wrongly.
- [ ] The telephone's wrong numbers; the timeline's pins in the wrong
      places.

### Moments worth a close look

- [ ] The prologue: the flat, the logos and act 1's movie, the first
      conversation's captions.
- [ ] Act 4: Smuggler's End, the darts and the tunnels, Hastings's call
      with the timeline in the flat.
- [ ] Acts 7 and 8: the cave, the summation, the credits.

### In the launcher

The checks the launcher's checklist asks for by hand
([../../README.md](../../README.md#in-the-launcher)), with the game's own
files:

- [ ] Add Game finds the folder; moved away, the game shows as missing,
      and Locate Game finds it again. Verify Game Files passes, and names
      a scene deleted or cut short.
- [ ] The icon is the game's; the details panel shows its facts, the
      release (1.0 or Patch 1) and English; the window title's options.
- [ ] Import Game from the CDs waits until each is added.
- [ ] Focus lost and regained mid-scene, in a conversation, and in a
      puzzle (which doesn't pause): the music and timers stop and go on.
- [ ] Pause/Break pauses and resumes; quitting while paused.
- [ ] The frame cap at 30 and 60: walking and fades keep their speed.
- [ ] Continue Game starts at the last save's scene; with the save
      deleted, the launcher says so.
- [ ] Game Controls: each action moved to another key, a mouse button
      and a controller's button works from it; the controller monitor's
      Live Action Preview shows it.
- [ ] A screenshot with the Screenshot Shortcut; with it on F11, F12
      opens the developers' code box.
- [ ] Play statistics after a session.

## Last checked

16 December 2026: a save made by the original (act 1, Poirot's flat)
checked by `awe save-check` and loaded by `awe page-shot
start:save:slot0`, on Linux: read and written back byte for byte, the
scene as its picture ([systems/saves.md](systems/saves.md)).

17 December 2026: a save made by Reluva in act 3 (the route's first 701
actions) loaded by the original and played from place to
place: no problems seen.

16 December 2026: `awe.engine` with this game's part added, on Linux:
the same record on each of three runs.

16 December 2026: the route played by the mouse in a window on the
English release, Linux, a virtual display (`awe game-run -play <route>
-mouse -3d -draw -sound`, Vulkan on llvmpipe): all 1,639 actions to the
credits, every frame drawn, 601.9 minutes of game time, in about 11.5
hours over three runs. The first crashed at action 1,001, after the
darts: Hastings's call showed the flat, whose timeline had rewound its
keys' video loops, and the window made their textures from pixels that
weren't there (fixed). Actions 1 to 1,000 were drawn in the first run,
995 on in the second and 1,230 on in the third, after the machine was
restarted. Screenshots every 50 actions looked right. The launcher's
`reluva euts`, with and without a sound device: the main menu as the
longplay's; Play Game ran the logos, act 1's movie and the flat's
conversation with captions; Escape opened the in-game menu. Ctrl with P
and S left the game as it was, S opened the save screen (`awe
page-shot`).

14 December 2026: the route steps on the English release, Linux. The
search found the same route as a search run apart from the test; the
route played the four ways, each to the credits.

13 December 2026: the commands above, on the English release, Linux;
`bink-check` over all 85 movies' first 12 frames, every pixel the same
as `binkw32.dll` 1.8s's.
