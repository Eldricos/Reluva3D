# The LEGO Chess engine

For Krisalis Software's LEGO Chess for Windows, whose own program it will
run from the player's copy ([PLAN.md](PLAN.md)). It's for this one game.
Engine id `legochess`, in `src/engines/legochess/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| LEGO Chess | `legochess` | LEGO Media, 1998 | Windows | None yet | Not yet recognised |

The CD's installer also names the game in Danish, French, German, Italian,
Norwegian and Spanish. Only the English release has been studied.

## Where it stands

It recognises nothing yet, and shows an empty screen. The files and the
program have been surveyed, and the program tried in Reluva's x86 emulator
outside the engine: [the first survey](research/first-survey.md). What
comes next is in [PLAN.md](PLAN.md#phases).

## Using it

The game can't be added or played yet.

## This folder

| Page | What's in it |
|---|---|
| This page | The game, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The plan: its phases and the decisions taken |
| [research/](research/README.md) | Working notes: [the first survey](research/first-survey.md) of the CD, an install and the program |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `legochess.cpp` | The `MetaEngine` (name, detection table, making an `Engine`) and the `Engine` |
| `tools/` | `reluva-tool legochess` commands (`reluva-tool help legochess` lists them) |

## Tests

- `reluva-tests legochess` runs its unit tests and its engine test
  (`tests/engines/legochess/`).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Plug-in:** one of the game's three renderers, a `KLIB_*_PlugIn.dll`
  beside its program: Software, Glide (for 3dfx cards) or DirectX.
- **Set:** the pieces and board a game is played with: Pirates, Western or
  Traditional, which the game's files call `staunton`.
- **Advisor:** either of the two characters beside the board in a game, who
  are films (`Advisors/`).
