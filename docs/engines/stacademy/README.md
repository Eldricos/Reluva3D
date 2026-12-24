# The Star Trek: Starfleet Academy engine

The engine is for one game: Interplay's Star Trek: Starfleet Academy for
Windows, a starship simulator with filmed scenes, on five CDs.
Engine id `stacademy`, in `src/engines/stacademy/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Star Trek: Starfleet Academy | `stacademy` | Interplay, 1997 | Windows | 1.00 (English, five CDs) | Imported and checked; not yet playable |

Another release is taken as *unknown release*, by its files' names.

## Where it stands

The game is recognised, imported from its CDs, and its files checked. It
can't be started yet. The plan is in [PLAN.md](PLAN.md).

## Using it

**Import Game…** with any of the five CDs, a copy of one, its image, or a
folder holding all of these; **Add Another CD…** adds the others. It needs
2.6 GB. **Add Game…** takes only a folder that has the CDs' files too
([systems/game-files.md](systems/game-files.md)). There is nothing to play
yet.

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The plan, its phases and the decisions taken |
| [systems/game-files.md](systems/game-files.md) | The files on the CDs and installed; recognising, importing and checking them |
| [research/](research/README.md) | Working notes: the first survey of the discs and programs |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `stacademy.cpp` | The `MetaEngine` (name, what the launcher is told) and the `Engine` |
| `detection.h`, `.cpp` | Recognising, importing and checking the game's files |
| `metadata/` | The game's details for the launcher |
| `tools/` | `reluva-tool stacademy` commands (`reluva-tool help stacademy` lists them) |

## Tests

- `reluva-tests stacademy` runs its unit tests and its engine test
  (`tests/engines/stacademy/`).
- A game-files test (`RELUVA_STACADEMY`, ctest
  `stacademy.gamedata.release`): see
  [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Create Mission:** the game's own battles between chosen ships, outside
  the campaign.
