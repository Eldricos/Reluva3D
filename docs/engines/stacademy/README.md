# The Star Trek: Starfleet Academy engine

The engine is for one game: Interplay's Star Trek: Starfleet Academy for
Windows, a starship simulator with filmed scenes, on five CDs.
Engine id `stacademy`, in `src/engines/stacademy/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Star Trek: Starfleet Academy | | Interplay, 1997 | Windows | None yet; 1.00 (English, five CDs) is the one studied | Not yet recognised |

## Where it stands

Started from the template: it recognises nothing yet, and shows an empty
screen. The plan is in [PLAN.md](PLAN.md).

## Using it

There is nothing to play yet.

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The plan, its phases and the decisions taken |
| [research/](research/README.md) | Working notes: the first survey of the discs and programs |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `stacademy.cpp` | The `MetaEngine` (name, detection table, making an `Engine`) and the `Engine` |
| `tools/` | `reluva-tool stacademy` commands (`reluva-tool help stacademy` lists them) |

## Tests

- `reluva-tests stacademy` runs its unit tests and its engine test
  (`tests/engines/stacademy/`).
- A game-files test, when it has one: see
  [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Create Mission:** the game's own battles between chosen ships, outside
  the campaign.
