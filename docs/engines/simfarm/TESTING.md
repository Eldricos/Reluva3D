# SimFarm: testing

## Automated checks

### Unit tests

`tests/engines/simfarm/unit/`, a file per topic, each a suite
`simfarm.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `simfarm.unit.controls` | Game Controls has the game's keys and buttons, each once |
| `simfarm.unit.detection` | Recognising a made-up install; importing it with a player's own files, and from a CD's folders and image; Verify Game Files naming what's missing or damaged |
| `simfarm.unit.formats` | The data viewer's readers of the archive, pictures, crops and farms, and a farm and its map drawn |
| `simfarm.unit.saves` | Which files *Continue Game* offers |

### The basic engine test

`simfarm.engine` (`tests/engines/simfarm/engine.cpp`), without the
game's files: a made-up install is found, imported, verified, and its program, a small
one of our own, run, against its record (`data/engine-record.txt`). It also
checks the settings file: made when it's missing, and a player's own kept.

How the program is given its input and files is tested with the
[shared host](../../common/x86/win16-host.md#sources-and-checks).

### The game-files test

```sh
RELUVA_SIMFARM=/path/to/simfarm ctest --test-dir build -j4 -R '^simfarm\.gamedata' --output-on-failure
```

`reluva-tool simfarm play` plays the game from the scripts in
`tests/engines/simfarm/scripts/`, on a clock of its own, so each run is the
same. The records hold checksums of what was on the screen, and whether
there was sound; the pictures are left in `build/gamedata/simfarm/`.

| Step | What it plays |
|---|---|
| `release` | Recognising the release |
| `farm` | A new farm: barley planted, its schedule, and four months at *Ultra* as it grows |
| `scenarios` | Each of the eight scenarios, by *New Game* |
| `windows` | The control bar's windows, and the *Farm Expert* |
| `map` | Each of the Map's views |
| `disasters` | Each of the six disasters, with its warning and sound |
| `airplane` | A year at *Ultra*, the town's vote for an airport, and a crop duster bought, filled, flown round and landed, then flown again and wrecked. It takes about a minute |
| `save` | A farm saved, in Reluva's folder and not the game's; loaded again; and the game's own *Exit* |
| `help` | The help by F1, Alt+F1, the menu and the Map's `?`; a link, back, the topics; and leaving from it |
| `controls` | Pause and the right button on other keys, which are letters again in a box for text; the Bank by its digits |
| `screen-size` | The title, the regions, a farm and the help at 800x600 and 1024x768 |

*Continue Game* is tried by hand: the scripts start the game without a farm.

### What the automated checks don't cover

How it sounds; how fast it is; a farm of many years; how it compares with
the original, which was done with pictures of it, by scripts that aren't
kept here ([how](REVERSE_ENGINEERING.md#methods)).

## A playthrough by hand

The menus are the program's own.

- [ ] Add the game's folder: its name, icon, version and details show.
- [ ] *Import Game...* from an install, from the CD and from an image of it;
      then *Verify Game Files* on each.
- [ ] Start it, and go past the title.
- [ ] File: *New Game*, then each of the eight scenarios, the outlined
      squares on the map of regions.
- [ ] File: *Save Game...*, *Save As...*, quit with *Exit*, start again and
      load it.
- [ ] File: *Load Crop...*, then plant that crop.
- [ ] Windows: each one opened, used, moved and closed.
- [ ] Speed: each, by the menu and by Ctrl+0 to Ctrl+4.
- [ ] Options: *Music* and *Sound* off and on; each of the *Auto* options;
      *Minimize Pause*.
- [ ] A crop planted, sprayed, harvested, stored and sold; animals bought
      and sold.
- [ ] Disasters: each, with its sound; then *Disable*.
- [ ] View: each of the three bars off and on.
- [ ] Help: *About SimFarm for Windows*, *Farm Expert*, *Help Index*, F1,
      and Alt+F1 on a window.
- [ ] The airplane: bought once the town has an airport, flown, landed at
      the airport, and wrecked elsewhere.
- [ ] *Continue Game*, and each farm in *Saved Games...*.
- [ ] Game Controls: a key, a button and a controller's button bound to
      something else.
- [ ] Manual Pause on, then Pause/Break, and another window in front: the
      farm and the music stop, and go on.
- [ ] *Screen Size* at each size; full screen; the window resized.
- [ ] A year played to its end, with its evaluation and balance sheet.

### What needs a person

Of the list above, what a script can't tell:

- [ ] By ear: the title's music, a farm's, and an effect such as a
      disaster's, with nothing broken up or cut short.
- [ ] The pace: that *Normal* and *Fast* are fit to play at, and *Ultra*
      isn't too fast to follow.
- [ ] A controller, all the way from the launcher to a crop planted.
- [ ] The airplane by hand, landed at the airport.
- [ ] A year played with crops sold, to the vote and the evaluation.
- [ ] The above on Windows and on macOS.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | 1.0c, English | Linux | With the game's own files, an install and its CD: recognised in the install and in the CD's `SIMFARM` folder; imported from the install, a copy of the CD and its image, by `reluva-tool import`, each copy the same as the install byte for byte; Verify Game Files on each, and naming all six files spoilt or removed on purpose. In the launcher: its name, icon and details, *Verify Game Files*, and *Start* saying it can't be played yet. Not checked: the *Import Game...* window itself, a real CD drive, Windows and macOS |
| 2026-12-31 | 1.0c, English | Linux | By scripts, looking at the pictures: every step above; every item of its menus; the help opened by its menu, F1 and Alt+F1, but its topics not read; every tool, crop and spray; the five kinds of things to buy; a crop planted, sprayed, harvested and sold; a loan; a crop loaded with *Load Crop...*; *Design Your Own*; three farms at *Ultra* past 2007; 36 games of up to 60 seconds with random clicks and keys. Not checked: in Reluva's window, or by a person; the sound, by ear |
| 2026-12-31 | 1.0c, English | Linux | In Reluva's window, with no window manager: added; its details, options, documents and play time; *Start* and *Continue Game*; Pause/Break and losing the focus, each holding the farm still for ten seconds and letting it go on; F1; its own *Exit*. By scripts, looking at the pictures: every step above. Not checked: the sound by ear, a controller, Windows and macOS |
| 2026-12-31 | 1.0c, English | Linux | Against pictures of the original on Windows 3.1, by scripts: every window its help shows, and a new farm, a scenario's and the Map at 800x600, pixel by pixel ([what came of it](UNCONFIRMED.md#settled)). The airplane landed at the airport; the words `ALIEN`, `LLAMA`, `FUND` and `CORN`; T and V; two farms with a loan, one paying it off in five years and one borrowing again and again for ten. Not checked: a farm that can't pay the bank; anything by a person; the original moving, or its sound |
| 2026-12-31 | 1.0c, English | Linux | The manual's page, made from the CD's `SIMFARM.MVB` and looked at in Chromium: all its text, links and own pictures. The data viewer, in its window: each page, and a farm moved about. Not checked: *User's Manual* clicked in the launcher's window; Windows and macOS |
| 2027-01-01 | 1.0c, English | Linux | Against a recording of the DOS version, by scripts: how long a week is at each speed, the prices in *Buy*, a loan of $40,000 paid twice, and the end of a year with the town's vote. Not checked: its sound, and what only the Windows version has |
