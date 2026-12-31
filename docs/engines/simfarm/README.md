# The SimFarm engine

Runs SimFarm's own 16-bit Windows program, from the player's copy, on
Reluva's [Windows 3.1](../../common/x86/win16.md). It's for this one game.
Engine id `simfarm`, in `src/engines/simfarm/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| SimFarm | `simfarm` | Maxis, copyright 1993 and 1994 | Windows 3.1 | None yet | Not yet recognised |

The release being worked on is 1.0c, English. The DOS version is another
program, which this doesn't run.

## Where it stands

Nothing plays yet: the engine recognises no release, and shows an empty
screen. [PLAN.md](PLAN.md) has what's to come, and in what order.

## Using it

There's nothing to use yet. What an install holds, and what's on the CD, is
in [systems/game-files.md](systems/game-files.md).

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
| `simfarm.cpp` | The `MetaEngine` (name, detection table, making an `Engine`) and the `Engine` |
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
