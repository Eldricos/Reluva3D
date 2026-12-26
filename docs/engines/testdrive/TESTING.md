# Test Drive: testing

## Automated checks

### Unit tests

`tests/engines/testdrive/unit/`, on data built in the tests (never the
game's files):

| Suite | What it checks |
|---|---|
| `testdrive.unit.detection` | Recognising a made-up install, and not the CGA disk's, nor one whose program hasn't the game's roads; Verify Game Files naming what's missing, damaged or cut short |
| `testdrive.unit.drawing` | Shapes, lines and letters on the screen, with what the original gets wrong at the left edge, and where the road is: level, climbing, bending, and past its end; between two steps, that nothing jumps |
| `testdrive.unit.driving` | The driving, on roads and with a car made in the test: the clock, gears, a blown engine, curves and skids, traffic, the radar and the police to a ticket, the road's end, the next car, the demonstration, and the original's mistakes that are kept |
| `testdrive.unit.formats` | Reading pictures, the list of cars, cars, their pages' animations, tunes and scores, and refusing damaged ones; writing scores, and which get a place |
| `testdrive.unit.input` | The controls: that each has a default and none clash, bound to other keys, the mouse and a joystick's events; a pad, a wheel, and a shifter with its clutch; a stage by the pad alone and one by a wheel; the lever from every gear to every other, turned back on the way; the screens by the pad |
| `testdrive.unit.playing` | The keys while driving; that *Smooth Driving* is the same drive; and the made-up install's drives, a picture a step: a stage to its end, the dealership, cars wrecked to *Game Over*, a demonstration, a pause, Esc, and a file that lacks a shape |
| `testdrive.unit.program` | Finding the program's roads, words, letters, colours, notes, random numbers, and what's drawn along the road, wherever they are, and not in a program without them |
| `testdrive.unit.sound` | Tunes tick by tick: lengths, gaps, repeats, one behind another, stopped, cut and turned off; a drive's engine, tyres and radar detector; the sound keys and pauses, on a screen and in a drive |
| `testdrive.unit.screens` | The picture's shape; waits, a pause and the keys on the screens; a name being typed; the points; and the way round, left alone, played to the score table, driven too slowly, and left |

What it shares is tested in `common.unit.dos_files` (DOS programs, EXEPACK
and ARC's methods), `common.unit.pc_speaker` (the speaker's wave) and
`common.unit.sdl_picture` (the picture's shape in the window, and the mouse
in it).

### The basic engine test

`testdrive.engine` (`tests/engines/testdrive/engine.cpp`), without the
game's files: a made-up install is recognised, started, driven for a moment
and left by its question, and shown by the data viewer page by page, against
its record (`data/engine-record.txt`).

### The game-files test

```sh
RELUVA_TESTDRIVE=/path/to/testdrive ctest --test-dir build -R '^testdrive\.gamedata' --output-on-failure
```

| Step | What it checks |
|---|---|
| `release` | Recognising the release |
| `files` | Every file read: how many shapes, stretches, steps and so on are in each, with a checksum (`reluva-tool testdrive check`) |
| `driving` | Four made-up drivers take every car over every stage: a checksum of the driving's numbers at every step (`reluva-tool testdrive drive-run`) |
| `playing` | The game played by keys in each of the five cars, from the intro to the score table: checksums of every picture shown and of the speaker's notes (`reluva-tool testdrive play-run`) |
| `viewer` | The data viewer, over every page: a checksum of its screens (`reluva-tool testdrive viewer-run`) |

`SCORES` is in no step, as it's the player's own.

### Against the original

The `driving` and `playing` steps say that the game is as it was, not that
it's the original's. After changing what it does, compare it with the
original's own
([the driving](REVERSE_ENGINEERING.md#the-driving-compared),
[its pictures](REVERSE_ENGINEERING.md#the-pictures-compared),
[the screens](REVERSE_ENGINEERING.md#the-screens-compared),
[the sound](REVERSE_ENGINEERING.md#the-sound-compared)).

### What the automated checks don't cover

The launcher's own windows with the game in them, how the sound sounds, and
the comparison with the original, which needs an emulator.

## A playthrough by hand

- [ ] Add the game's folder: its name, icon, version and details show.
- [ ] Verify Game Files passes; with a file renamed, it names the file.
- [ ] Start it and wait: the intro, the score table, the credits, some of
      the cars' pages, a demonstration, and the intro again.
- [ ] A key goes on to the cars. Up and Down turn their pages, and Enter
      takes one: its driver shuts the window and drives off.
- [ ] The car stands at the first stage's start. Up and A drive off; the
      needles, the wheel and the mirror move.
- [ ] Change up and down with A and Z, with Up held: the lever shows and
      goes away. D keeps it there.
- [ ] Hold Left and Right with Up: the car steers and speeds up at once.
- [ ] P pauses; any key goes on. Switching to another window lets go of
      the keys.
- [ ] Speed past a radar trap: the detector lights up, the police car comes
      up in the mirror, passes, and stops us; the ticket.
- [ ] Drive into the cliff: the windscreen breaks; a key brings the next
      car. After the last, *Game Over*, and a key goes on to the score table.
- [ ] Drive to a stage's end: the car stops by itself, and the gas station
      follows, with the average speed, the time and the points; then the next
      stage. After the fifth, the dealership and its note, by keys.
- [ ] Drive a stage at under 50 miles an hour: the game ends at the station.
- [ ] A score that's good enough asks for a name, with Backspace, Delete,
      Insert and the arrows. It's in the table then, and still after the game
      is started again; the folder's own `SCORES` hasn't changed.
- [ ] Choose a car after a game: the same one again, or another.
- [ ] A tune plays in the intro, while choosing a car, at the gas station and
      while typing a name, and stops with its screen. The engine's note follows
      its revs, the tyres screech in a skid, and the radar detector beeps
      while it's lit. P is silent.
- [ ] Game Controls lists the driving, the screens and the sound. Accelerate on
      another key works, and the up arrow no longer does.
- [ ] With a pad: choose a car, drive off, change gear both ways (the shoulder
      buttons, and A held with a direction), pause and leave.
- [ ] With a wheel: the car's wheel follows it, and the pedals work. With an
      H-pattern shifter, set up in Game Settings: each gear, and *Require
      Clutch*.
- [ ] With *Manual Pause* on, Pause/Break stops a drive and its sound, and a tune
      and its screen; both go on where they were.
- [ ] Ctrl-Q turns the sound off, and Ctrl-S on again: an engine is heard
      again, a tune only with the next screen that has one.
- [ ] Esc while driving goes to the intro; on any other screen it asks, and
      only Y leaves.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | 1.1, EGA | Linux, on a virtual screen | In the launcher, by sent clicks: its name, generated icon and details; Verify Game Files, with the files whole, and with `VETTE.SS` missing and `GAS.PES` cut short; Start's message. Add Game's own window wasn't used, nor by a person |
| 2026-12-25 | 1.1, EGA | Linux, on a virtual screen | The driving in the game's window, by sent keys: off in the Countach, up two gears, steering, a pause, a wreck, the next car, and Esc. Not by a person |
| 2026-12-25 | 1.1, EGA | Linux, on a virtual screen | The screens in the game's window, by sent keys: the intro, two cars' pages, the Lotus chosen and driven off in, Esc to the intro, and out by its question. Not by a person |
| 2026-12-25 | 1.1, EGA | Linux, on a virtual screen, the sound written to a file | The sound in the game's window, by sent keys, and then measured in the file: the intro's notes, the engine's by its revs, silence after a wreck, Ctrl-Q and Ctrl-S, and a pause. Not listened to |
| 2026-12-25 | 1.1, EGA | Linux, on a virtual screen | The controls, by sent keys: *Accelerate* put on W, with which the up arrow did nothing and W drove; *Manual Pause*, the picture the same for 2.5 seconds and the sound silent, and on again at the same speed. Not by a person, and no pad or wheel |
| 2026-12-25 | 1.1, EGA | Linux, on a virtual screen | The whole game in its window and in real time, by the keys of a made-up driver that followed the car's state: a drive in each of the five cars. The Countach, the Porsche and the Corvette were driven from the intro through all five stages, with tickets, wrecks and the gas stations, to the dealership, its note and the score table, in about half an hour each (the Porsche as far as the dealership), the longest of the driving's steps 0.10 seconds. The Testarossa and the Lotus were stopped at the third station for being under 50 miles an hour. Not by a person |
| 2026-12-25 | 1.1, EGA | Linux, on a virtual screen | Left alone: the intro, the scores, the credits, the cars' pages, a demonstration, and the intro again. From a folder without `SCORES`: *Game Over*, a name typed and mended with Backspace, Left and Delete, in the table then and after starting the game again, and nothing written to the folder. Not by a person |
| 2026-12-25 | 1.1, EGA | Linux, on a virtual screen | The launcher, by sent clicks: Game Settings, with the reason there's no frame cap; Game Controls, with every control and its defaults; *Accelerate* cleared and bound to W there, and saved; the game started from the launcher, W driving; its window losing focus, which dimmed and stopped it, and getting it back; and back in the launcher after leaving. Not by a person |
