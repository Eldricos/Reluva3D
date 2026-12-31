# The SimFarm engine

Runs SimFarm's own 16-bit Windows program, from the player's copy, on
Reluva's [Windows 3.1](../../common/x86/win16.md). It's for this one game.
Engine id `simfarm`, in `src/engines/simfarm/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| SimFarm | `simfarm` | Maxis, copyright 1993 and 1994 | Windows 3.1 | 1.0c, English | Recognised, imported and checked; can't be played yet |

Another release of the Windows program is taken for an *unknown release*,
by its files' names. The DOS version is another program, which this doesn't
run.

## Where it stands

The game can be added to the library, with its name, icon and details,
imported and verified. It can't be played yet: *Start* says so.
[PLAN.md](PLAN.md) has what's to come, and in what order.

## Using it

- **From an install:** *Add Game...* with its folder, or *Import Game...* to
  copy it into the library, with the crops and saved games added to it.
- **From the CD:** *Import Game...* with the CD's drive, a copy of its
  files, or a folder with an image of it (`.cue` or `.iso`). The game is on
  it ready to run, so its setup isn't needed.
- What's copied, and what an install and the CD hold:
  [systems/game-files.md](systems/game-files.md).

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The plan, its phases and the decisions taken |
| [formats/megadata.md](formats/megadata.md) | `MEGADATA.IDX` and `MEGADATA.EEA`, the archive of tiles, cards and texts |
| [formats/crp.md](formats/crp.md) | `.CRP`, a crop |
| [systems/game-files.md](systems/game-files.md) | The install, the CD, the settings, and what the program opens and writes |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `simfarm.cpp` | The `MetaEngine`, and the `Engine`, which says the game can't be played yet |
| `detection.cpp` | The releases recognised, *Import Game...* and *Verify Game Files* |
| `metadata/simfarm.ini` | The launcher's details of the game |
| `tools/` | `reluva-tool simfarm` commands (`reluva-tool help simfarm` lists them) |

## Tests

- `reluva-tests simfarm` runs its unit tests and its engine test
  (`tests/engines/simfarm/`).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Crop definition:** a `.CRP` file, one crop. The program comes with 24
  and plays with 16 at a time; *Load Crop...* swaps one in.
- **Farm Expert:** the game's own pages of advice, a window with a picture
  and a text for each subject.
- **MFC:** the Microsoft Foundation Classes, the C++ library between the
  game's code and Windows, linked into the program.
