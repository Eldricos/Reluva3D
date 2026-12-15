# The Battleship: Surface Thunder engine

Battleship: Surface Thunder (Hasbro Interactive, 2000), by Meyer/Glass
Interactive: the board game's Classic mode in 3D, and Arcade Battleship,
a real-time naval action game. An engine for this one game, whose own
program, `Battleship2.exe`, is to be run in Reluva's x86 interpreter
with Windows and DirectX stood in for ([PLAN.md](PLAN.md)). Engine id `surfacethunder`, in `src/engines/surfacethunder/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Battleship: Surface Thunder | `surfacethunder` | Hasbro Interactive, 2000 | Windows | English 1.0 (`Battleship2.exe`, `Data.mgf`); any other by its files' names, as an unknown release | Recognised and imported; its program runs in a tool to Classic's board |

## Where it stands

It recognises the English 1.0 release, and other releases by their
files' names, and imports the game from its CD, an install, or both, into
one folder ([systems/game-files.md](systems/game-files.md)). It reads
the archives every data file is in ([formats/mgf.md](formats/mgf.md)).
The game's
own program runs in the x86 interpreter, from a tool for now, through
the intro and the menus to Classic Battleship's board
([systems/running.md](systems/running.md)); started from the launcher,
the engine still shows an empty screen. The plan is in
[PLAN.md](PLAN.md).

## Using it

*Import Game...* in the launcher, with the CD (or a copy of it), takes
the game's files out of the CD's cabinet and copies its movies and music
beside them, 214 MB, into a folder of its own; it needs no CD after.
Started from an install folder, *Add CD or installed game...* adds the
CD. *Add Game...* recognises an install folder as it is, but without the
CD's `RESOURCE` folder the game won't be able to run from it.

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| `formats/` | A page per file format: [mgf.md](formats/mgf.md), the archives every data file is in |
| `systems/` | A page per part of how the game behaves: [game-files.md](systems/game-files.md), the game's files and importing them; [running.md](systems/running.md), running the game's own program |
| `research/` | Working notes: address maps, raw findings, notes on recordings |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |
| [PLAN.md](PLAN.md) | The plan, its phases and the decisions taken |

## Code

| Path | What |
|---|---|
| `surfacethunder.cpp` | The `MetaEngine` (name, detection, importing, making an `Engine`) and the `Engine` |
| `formats/mgf.cpp` | Reading the MGF archives |
| `host/game_process.cpp` | The game's program in the x86 interpreter: its drives, registry and stand-ins |
| `detection.cpp` | Recognising the release, and finding and importing the game's parts: an install, the CD's cabinet and its `RESOURCE` folder |
| `tools/` | `reluva-tool surfacethunder` commands (`reluva-tool help surfacethunder` lists them) |

## Tests

- `reluva-tests surfacethunder` runs its unit tests and its engine test
  (`tests/engines/surfacethunder/`).
- A game-files test, when it has one: see
  [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).
