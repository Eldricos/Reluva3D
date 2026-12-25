# The Test Drive engine

Test Drive (Distinctive Software, published by Accolade, 1987) for DOS,
rewritten to be played from the player's own files. It's for this one
game. Engine id `testdrive`, in `src/engines/testdrive/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Test Drive | `testdrive` | Accolade, 1987 | DOS | 1.1, English, the EGA disk | Playable: from the intro to the dealership and the score table, in each car, by the keyboard, a pad or a wheel, with its sound. No playthrough by a person recorded |

Another release for EGA is taken as *unknown release*, if its files' names
are there and its program has the game's roads, words, letters, colours, notes and random numbers
([tdega-exe.md](formats/tdega-exe.md#in-reluva)).
CGA and Hercules have a program of their own, `TDCGA.EXE`, on the game's
other disk; this doesn't run it, and a folder with only that isn't
recognised.

### The release

`TDEGA.EXE` and the 30 files of data are each the size they are in a
[published listing](https://dosdays.co.uk/topics/Games/game_td.php) of
1.1's second disk, its files dated to 12 November 1987. That it's 1.1
rests on this *(inferred)*: the program doesn't say, and the same page
knows of a 1.0 without listing its files. `TD.EXE` is the size of that
disk's `TDH.EXE`, the menu for a hard disk, and `SCORES` has been played
with.

The copy worked from has had the game's check for its own floppy disk
stepped over ([tdega-exe.md](formats/tdega-exe.md#the-disk-check)).
Reluva has no use for the check, and its detection reads only a program's
first 5,000 bytes and its size, so a copy with the check whole is the same
release to it *(inferred: the published size is the same, and the changes
are past those bytes)*.

## Where it stands

- The launcher finds the game, names it, shows its details and checks its
  files.
- Every file the game has is read, and the data viewer shows what's in it
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-tools)).
- It can be played from its intro to its score table: the choice of cars,
  the five stages, the gas stations, the dealership, and the demonstration
  ([screens.md](systems/screens.md)). The driving has the original's numbers
  and pictures at every step ([driving.md](systems/driving.md),
  [road-drawing.md](systems/road-drawing.md)), and the other screens its
  pictures at the same ticks. The keys are in
  [controls.md](systems/controls.md).
- The scores are kept in Reluva's folder for the game, starting from those in
  `SCORES`, which is never written.
- The speaker plays what the original has it play, tick for tick: the tunes,
  the engine, the tyres and the radar detector ([sound.md](systems/sound.md)).
- Every control can be changed in Game Controls, and a pad, a racing wheel,
  pedals and an H-pattern shifter work ([controls.md](systems/controls.md#in-reluva)).

The plan is in [PLAN.md](PLAN.md).

## Using it

**Add Game…** with the folder holding `TDEGA.EXE`: the files of the EGA
disk, copied as they are. There's nothing to import. `TD.EXE`, the menu
that asks which screen the computer has, isn't needed, and nor is `SCORES`.

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| [formats/tdega-exe.md](formats/tdega-exe.md) | The program: how it's packed, and what it holds, the roads among it |
| [formats/pes.md](formats/pes.md) | `*.PES`: pictures |
| [formats/car-bin.md](formats/car-bin.md) | `<car>.BIN`: a car's figures |
| [formats/car-text.md](formats/car-text.md) | `CARS.TXT` and `<car>.SS`: the list of cars, and their pages' animations |
| [formats/tdsnd-snd.md](formats/tdsnd-snd.md) | `TDSND.SND`: the tunes |
| [formats/scores.md](formats/scores.md) | `SCORES`: the score table |
| [systems/screens.md](systems/screens.md) | The screens around the driving, from the intro to the score table, and the points |
| [systems/driving.md](systems/driving.md) | The driving: the car, the road, the traffic and the police |
| [systems/road-drawing.md](systems/road-drawing.md) | The view through the windscreen and in the mirror, wrecks, and the dealership |
| [systems/dashboard.md](systems/dashboard.md) | The car from inside: needles, digits, wheel, gear lever, radar detector |
| [systems/controls.md](systems/controls.md) | The keys, the joystick, and other controllers |
| [systems/sound.md](systems/sound.md) | The speaker: the tunes, the engine, the tyres and the radar detector |
| [research/addresses.md](research/addresses.md) | Where things are in `TDEGA.EXE` |
| [PLAN.md](PLAN.md) | The plan, its phases and decisions |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `testdrive.cpp` | The `MetaEngine` (the releases, checking files, what the launcher offers) and the `Engine` |
| `game_files.cpp` | The files the game needs, and whether each is whole |
| `game_data.cpp` | All of them, read |
| `formats/` | A reader for each kind of file |
| `game/` | `game.cpp`, the way through the game; its screens (`intro.cpp`, `car_pages.cpp`, `gas_station.cpp`, `score_screens.cpp`); the driving (`driving.cpp`, `traffic.cpp`), its picture (`driving_screen.cpp` and what it's made of), and `player_driver.cpp`, which has the player drive; what the player does (`player_input.cpp`, `driving_keys.cpp`); the sound (`sound.cpp`, `tune_player.cpp`) |
| `pages/` | The data viewer |
| `metadata/` | The details the launcher shows |
| `tools/` | `reluva-tool testdrive` commands (`reluva-tool help testdrive` lists them) |

## Tests

- `reluva-tests testdrive` runs its unit tests and its engine test
  (`tests/engines/testdrive/`).
- `testdrive.gamedata` checks the game's own files.
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).
