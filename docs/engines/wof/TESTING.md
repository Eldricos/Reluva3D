# Wheel of Fortune: testing

## Automated checks

### Unit tests

`tests/engines/wof/unit/`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `wof.unit.detection` | Recognising a made-up copy, only with all six files; Verify Game Files naming what's missing or damaged; nothing offered to import |
| `wof.unit.formats` | Each reader on a program, pictures, puzzles and champions made up in `tests/engines/wof/install.cpp`; a program whose tables aren't where the 1987 release's are refused; damaged files refused by name, or read without harm |

### The basic engine test

`wof.engine` (`tests/engines/wof/engine.cpp`), without the game's files: a
made-up copy is found and checked, starting it is refused with a reason and
nothing written, and its data viewer goes through every page, all against
its record (`data/engine-record.txt`).

### The game-files test

Not yet.

### What the automated checks don't cover

The 1987 release itself: that its own files are recognised and read, and that
one that's damaged is named. All need the game.

## A playthrough by hand

- [ ] Add the game's folder: its name, language and details show, with
  *Detection only* and a generated icon (the game has none).
- [ ] Verify Game Files passes; with `WHEELS.DAT` changed in a copy, it's
  named.
- [ ] Starting it says that it can't be played yet, and goes back to the
  launcher.
- [ ] `reluva-viewer <game folder>`: on the Wheel page the wedge drawn is
  the one marked in the list, in all three rounds; the tunes sound right;
  the puzzles read as phrases.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | The 1987 release | Linux, on a virtual display | The launcher's three, by an AI tool with a script: the entry was written in `reluva.ini`, not made with **Add Game…** |
| 2026-12-25 | The 1987 release | Linux, on a virtual display | Every page of the data viewer, by an AI tool with a script. The tunes were played, but not heard |
