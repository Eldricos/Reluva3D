# SimFarm: testing

## Automated checks

### Unit tests

`tests/engines/simfarm/unit/`, a file per topic, each a suite
`simfarm.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `simfarm.unit.detection` | Recognising a made-up install; importing it with a player's own files, and from a CD's folders and image; Verify Game Files naming what's missing or damaged; and starting it, which says it can't be played yet |

### The basic engine test

`simfarm.engine` (`tests/engines/simfarm/engine.cpp`), without the
game's files: a made-up install is found, imported, verified and started,
against its record (`data/engine-record.txt`).

### The game-files test

Not yet: it comes with the game running ([PLAN.md](PLAN.md)).

### What the automated checks don't cover

The game itself, as it doesn't run yet.

## A playthrough by hand

For when it runs. The menus are the program's own.

- [ ] Add the game's folder: its name, icon, version and details show.
- [ ] *Import Game...* from an install, from the CD and from an image of it;
      then *Verify Game Files* on each.
- [ ] Start it, and go past the title.
- [ ] File: *New Game*, then *Load Game...* with each of the eight
      scenarios.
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
- [ ] A year played to its end, with its evaluation and balance sheet.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | 1.0c, English | Linux | With the game's own files, an install and its CD: recognised in the install and in the CD's `SIMFARM` folder; imported from the install, a copy of the CD and its image, by `reluva-tool import`, each copy the same as the install byte for byte; Verify Game Files on each, and naming all six files spoilt or removed on purpose. In the launcher: its name, icon and details, *Verify Game Files*, and *Start* saying it can't be played yet. Not checked: the *Import Game...* window itself, a real CD drive, Windows and macOS |
