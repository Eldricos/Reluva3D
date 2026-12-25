# Test Drive: testing

## Automated checks

### Unit tests

`tests/engines/testdrive/unit/`, on data built in the tests (never the
game's files):

| Suite | What it checks |
|---|---|
| `testdrive.unit.detection` | Recognising a made-up install, and not the CGA disk's, nor one whose program hasn't the game's roads; Verify Game Files naming what's missing, damaged or cut short |
| `testdrive.unit.driving` | The driving, on roads and with a car made in the test: the clock, gears, a blown engine, curves and skids, traffic, the radar and the police to a ticket, the road's end, the next car, the demonstration, and the original's mistakes that are kept |
| `testdrive.unit.formats` | Reading pictures, the list of cars, cars, their pages' animations, tunes and scores, and refusing damaged ones |
| `testdrive.unit.program` | Finding the program's roads, letters, colours, notes and random numbers wherever they are, and not in a program without them |

The readers it shares are in `common.unit.dos_files`: DOS programs, EXEPACK
and ARC's methods.

### The basic engine test

`testdrive.engine` (`tests/engines/testdrive/engine.cpp`), without the
game's files: a made-up install is recognised and started, and shown by the
data viewer page by page, against its record (`data/engine-record.txt`).

### The game-files test

```sh
RELUVA_TESTDRIVE=/path/to/testdrive ctest --test-dir build -R '^testdrive\.gamedata' --output-on-failure
```

| Step | What it checks |
|---|---|
| `release` | Recognising the release |
| `files` | Every file read: how many shapes, stretches, steps and so on are in each, with a checksum (`reluva-tool testdrive check`) |
| `driving` | Four made-up drivers take every car over every stage: a checksum of the driving's numbers at every step (`reluva-tool testdrive drive-run`) |
| `viewer` | The data viewer, over every page: a checksum of its screens (`reluva-tool testdrive viewer-run`) |

`SCORES` is in no step, as it's the player's own.

### Against the original

The `driving` step says that the driving is as it was, not that it's the
original's. After changing what it does, compare it with the original's own
([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-driving-compared)).

### What the automated checks don't cover

The launcher's own windows with the game in them, and the comparison with
the original's driving, which needs an emulator.

## A playthrough by hand

- [ ] Add the game's folder: its name, icon, version and details show.
- [ ] Verify Game Files passes; with a file renamed, it names the file.
- [ ] Start it: it says that it can't be played yet.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | 1.1, EGA | Linux, on a virtual screen | In the launcher, by sent clicks: its name, generated icon and details; Verify Game Files, with the files whole, and with `VETTE.SS` missing and `GAS.PES` cut short; Start's message. Add Game's own window wasn't used, nor by a person |
