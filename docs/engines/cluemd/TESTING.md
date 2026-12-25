# Clue: Master Detective: testing

## Automated checks

### Unit tests

`tests/engines/cluemd/unit/`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `cluemd.unit.detection` | Recognising a made-up install, its names in either case; that no other engine takes its folder, nor it the 1998 Clue's; and Verify Game Files naming what's missing, damaged or cut short |
| `cluemd.unit.pictures` | The screens, the cards, the figures with each suspect's colours, and the font, for EGA and CGA; files too short, and lines too long |
| `cluemd.unit.program_data` | The text, the menus and the board found in a made-up program; and programs with a wrong byte, refused or read but never crashing |

### The basic engine test

`cluemd.engine` (`tests/engines/cluemd/engine.cpp`), without the game's
files: a made-up install is found and started, against its record
(`data/engine-record.txt`). For now, starting it says that the game can't be
played yet. Every page of the data viewer is shown too, with keys and clicks.

### The game-files test

```sh
RELUVA_CLUEMD=/path/to/clue ctest --test-dir build -R '^cluemd\.gamedata' --output-on-failure
```

| Step | What it does |
|---|---|
| `release` | Recognises the release, and checks every file Reluva needs |
| `data` | Reads every picture for EGA and CGA, the font, the text and the board, and compares their checksums |
| `viewer` | Draws each of the data viewer's pages |

### What the automated checks don't cover

The launcher's and the viewer's windows: how the game's entry, icon and
details look, and how the viewer's pages do on a screen.

## A playthrough by hand

- [ ] Add the game's folder: its name, icon and details show, and no other
      game is offered for it.
- [ ] Verify Game Files says that nothing is wrong.
- [ ] Rename `CARDS.EGA`: Verify Game Files names it.
- [ ] Open the folder in `reluva-viewer`: Tab goes through six pages, and
      each does what its bottom line says. A click on the Board page chooses
      the place there.
- [ ] Play it: a message says that it can't be played yet, and the launcher
      goes on.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | English | Linux, on a virtual screen | The game's entry, already in the launcher's settings: its name, icon and details, Start's message, and Verify Game Files. By `reluva-tool`: finding the game, and naming a file that's missing, cut short, or has one byte changed. Not checked: the Add Game window |
| 2026-12-25 | English | Linux, on a virtual screen | The data viewer in its window: Tab, the arrows on the Cards page, and Escape. Every page by `reluva-tool`, looked at. Not checked: the mouse in its window |
