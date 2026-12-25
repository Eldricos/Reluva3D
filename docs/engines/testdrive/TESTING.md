# Test Drive: testing

## Automated checks

### Unit tests

`tests/engines/testdrive/unit/`, on data built in the tests (never the
game's files):

| Suite | What it checks |
|---|---|
| `testdrive.unit.detection` | Recognising a made-up install, and not the CGA disk's; reading the list of cars; Verify Game Files naming what's missing, damaged or cut short |

### The basic engine test

`testdrive.engine` (`tests/engines/testdrive/engine.cpp`), without the
game's files: a made-up install is recognised and started, against its
record (`data/engine-record.txt`).

### The game-files test

```sh
RELUVA_TESTDRIVE=/path/to/testdrive ctest --test-dir build -R '^testdrive\.gamedata' --output-on-failure
```

| Step | What it checks |
|---|---|
| `release` | Recognising the release |

### What the automated checks don't cover

The launcher's own windows with the game in them.

## A playthrough by hand

- [ ] Add the game's folder: its name, icon, version and details show.
- [ ] Verify Game Files passes; with a file renamed, it names the file.
- [ ] Start it: it says that it can't be played yet.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | 1.1, EGA | Linux, on a virtual screen | In the launcher, by sent clicks: its name, generated icon and details; Verify Game Files, with the files whole, and with `VETTE.SS` missing and `GAS.PES` cut short; Start's message. Add Game's own window wasn't used, nor by a person |
