# The Battleship: Surface Thunder engine

Battleship: Surface Thunder (Hasbro Interactive, 2000), by Meyer/Glass
Interactive: the board game's Classic mode in 3D, and Arcade Battleship,
a real-time naval action game. An engine for this one game, whose own
program, `Battleship2.exe`, is to be run in Reluva's x86 interpreter
with Windows and DirectX stood in for ([PLAN.md](PLAN.md)). Engine id `surfacethunder`, in `src/engines/surfacethunder/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Battleship: Surface Thunder | `surfacethunder` | Hasbro Interactive, 2000 | Windows | None yet | Not yet recognised |

## Where it stands

Started from the template: it recognises nothing yet, and shows an empty
screen.

## Using it

Nothing to use yet: the plan is in [PLAN.md](PLAN.md).

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| `formats/` | A page per file format, as it's worked out |
| `systems/` | A page per part of how the game behaves (scripts, dialogue, saves, AI...) |
| `research/` | Working notes: address maps, raw findings, notes on recordings |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |
| [PLAN.md](PLAN.md) | The plan, its phases and the decisions taken |

## Code

| Path | What |
|---|---|
| `surfacethunder.cpp` | The `MetaEngine` (name, detection table, making an `Engine`) and the `Engine` |
| `tools/` | `reluva-tool surfacethunder` commands (`reluva-tool help surfacethunder` lists them) |

## Tests

- `reluva-tests surfacethunder` runs its unit tests and its engine test
  (`tests/engines/surfacethunder/`).
- A game-files test, when it has one: see
  [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).
