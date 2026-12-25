# Test Drive: testing

## Automated checks

### Unit tests

`tests/engines/testdrive/unit/`, on data built in the tests (never the
game's files):

| Suite | What it checks |
|---|---|
| `testdrive.unit.detection` | Recognising a made-up install, and not the CGA disk's, nor one whose program hasn't the game's roads; Verify Game Files naming what's missing, damaged or cut short |
| `testdrive.unit.drawing` | Shapes, lines and letters on the screen, with what the original gets wrong at the left edge, and where the road is: level, climbing, bending, and past its end |
| `testdrive.unit.driving` | The driving, on roads and with a car made in the test: the clock, gears, a blown engine, curves and skids, traffic, the radar and the police to a ticket, the road's end, the next car, the demonstration, and the original's mistakes that are kept |
| `testdrive.unit.formats` | Reading pictures, the list of cars, cars, their pages' animations, tunes and scores, and refusing damaged ones |
| `testdrive.unit.playing` | The keys; and the made-up install played, a picture a step: five stages to the dealership, five cars wrecked to *Game Over*, a pause, Esc, and a file that lacks a shape |
| `testdrive.unit.program` | Finding the program's roads, letters, colours, notes, random numbers, and what's drawn along the road, wherever they are, and not in a program without them |

The readers it shares are in `common.unit.dos_files`: DOS programs, EXEPACK
and ARC's methods.

### The basic engine test

`testdrive.engine` (`tests/engines/testdrive/engine.cpp`), without the
game's files: a made-up install is recognised and driven for a moment, and shown by the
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
| `playing` | The game played by keys in each of the five cars, from the first stage to the dealership: a checksum of every picture shown (`reluva-tool testdrive play-run`) |
| `viewer` | The data viewer, over every page: a checksum of its screens (`reluva-tool testdrive viewer-run`) |

`SCORES` is in no step, as it's the player's own.

### Against the original

The `driving` and `playing` steps say that the driving and its pictures are
as they were, not that they're the original's. After changing what they do,
compare them with the original's own
([the driving](REVERSE_ENGINEERING.md#the-driving-compared),
[the pictures](REVERSE_ENGINEERING.md#the-pictures-compared)).

### What the automated checks don't cover

The launcher's own windows with the game in them, and the comparison with
the original's driving and pictures, which needs an emulator.

## A playthrough by hand

- [ ] Add the game's folder: its name, icon, version and details show.
- [ ] Verify Game Files passes; with a file renamed, it names the file.
- [ ] Start it: the first car of `CARS.TXT` stands at the first stage's
      start. Up and A drive off; the needles, the wheel and the mirror move.
- [ ] Change up and down with A and Z, with Up held: the lever shows and
      goes away. D keeps it there.
- [ ] Hold Left and Right with Up: the car steers and speeds up at once.
- [ ] P pauses; any key goes on. Switching to another window lets go of
      the keys.
- [ ] Speed past a radar trap: the detector lights up, the police car comes
      up in the mirror, passes, and stops us; the ticket.
- [ ] Drive into the cliff: the windscreen breaks; a key brings the next
      car. After the last, *Game Over*, and a key ends the game.
- [ ] Drive to a stage's end: the car stops by itself, and the next stage
      starts. After the fifth, the dealership and its note, by keys.
- [ ] Esc leaves the game while driving.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | 1.1, EGA | Linux, on a virtual screen | In the launcher, by sent clicks: its name, generated icon and details; Verify Game Files, with the files whole, and with `VETTE.SS` missing and `GAS.PES` cut short; Start's message. Add Game's own window wasn't used, nor by a person |
| 2026-12-25 | 1.1, EGA | Linux, on a virtual screen | The driving in the game's window, by sent keys: off in the Countach, up two gears, steering, a pause, a wreck, the next car, and Esc. Not by a person |
