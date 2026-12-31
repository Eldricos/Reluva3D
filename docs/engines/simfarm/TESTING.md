# SimFarm: testing

## Automated checks

### Unit tests

`tests/engines/simfarm/unit/`, a file per topic, each a suite
`simfarm.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `simfarm.unit.detection` | The engine is registered, and doesn't take an empty folder for the game |

### The basic engine test

`simfarm.engine` (`tests/engines/simfarm/engine.cpp`), without the
game's files: that an empty install isn't taken for the game, against its
record (`data/engine-record.txt`).

### The game-files test

Not yet: it comes with the game running ([PLAN.md](PLAN.md)).

### What the automated checks don't cover

The game itself, as it doesn't run yet.

## A playthrough by hand

For when it runs. The menus are the program's own.

- [ ] Add the game's folder: its name, icon, version and details show.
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
| | | | Nothing yet |
