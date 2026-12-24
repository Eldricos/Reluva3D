# Star Trek: Starfleet Academy: testing

## Automated checks

### Unit tests

`tests/engines/stacademy/unit/`, a file per topic, each a suite
`stacademy.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `stacademy.unit.detection` | Recognising the game, which CDs are missing, and Verify Game Files naming what's missing or damaged |
| `stacademy.unit.import` | Importing it from images side by side, copies added one at a time, an install with the CDs copied together, and an import |

### The basic engine test

`stacademy.engine` (`tests/engines/stacademy/engine.cpp`), without the
game's files: made-up CDs imported, recognised and verified, against its
record (`data/engine-record.txt`).

### The game-files test

```sh
RELUVA_STACADEMY=/path/to/import ctest --test-dir build -R '^stacademy\.gamedata' --output-on-failure
```

Its one step, `release`, recognises an import made from the five CDs, and
checks its list of files and that each is whole.

### What the automated checks don't cover

The game itself: nothing of it runs yet.

## A playthrough by hand

To be written once the game runs.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English 1.00 | Linux | The five images imported with `reluva-tool import`; every file compared with the images', and with an install's. Not tried in the launcher |
