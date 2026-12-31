# Galaxy Angel: testing

## Automated checks

### Unit tests

`tests/engines/ikusa/unit/`, a file per topic, each a suite
`ikusa.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `ikusa.unit.detection` | The engine is there, and takes an empty folder for no game |

### The basic engine test

`ikusa.engine` (`tests/engines/ikusa/engine.cpp`), without the game's
files, against its record (`data/engine-record.txt`). So far it only
checks that an empty install isn't taken for a game.

### The game-files test

Not yet. It will take the game's folder from `RELUVA_GALAXYANGEL`
([PLAN.md](PLAN.md#phases)).

### What the automated checks don't cover

- **The game:** nothing of it is recognised or run yet.
- **Whether text is right.** Wrong Japanese is easy to miss for someone
  who can't read it. A checksum of a screen says that it changed, not that
  it's right.

## A playthrough by hand

Nothing to play yet.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| | | | |
