# Wheel of Fortune: testing

## Automated checks

### Unit tests

`tests/engines/wof/unit/`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `wof.unit.detection` | Recognising a made-up copy, only with all six files; Verify Game Files naming what's missing or damaged; nothing offered to import |

### The basic engine test

`wof.engine` (`tests/engines/wof/engine.cpp`), without the game's files: a
made-up copy is found and checked, and starting it is refused with a reason
and nothing written, against its record (`data/engine-record.txt`).

### The game-files test

Not yet.

### What the automated checks don't cover

The 1987 release itself: that its own files are recognised, and that one
that's damaged is named. Both need the game.

## A playthrough by hand

- [ ] Add the game's folder: its name, language and details show, with
  *Detection only* and a generated icon (the game has none).
- [ ] Verify Game Files passes; with `WHEELS.DAT` changed in a copy, it's
  named.
- [ ] Starting it says that it can't be played yet, and goes back to the
  launcher.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | The 1987 release | Linux, on a virtual display | The list above, by an AI tool with a script: the launcher's entry was written in `reluva.ini`, not made with **Add Game…** |
