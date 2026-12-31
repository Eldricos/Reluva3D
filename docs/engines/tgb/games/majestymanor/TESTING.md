# The Haunting of Majesty Manor: testing

## Automated checks

### Unit tests

`tests/engines/tgb/unit/`, a file per topic, each a suite
`tgb.unit.<topic>`, on data built in the tests (never the game's files):

| Suite | What it checks |
|---|---|
| `tgb.unit.detection` | The engine is there, and doesn't take an empty folder for a game |

### The basic engine test

`tgb.engine` (`tests/engines/tgb/engine.cpp`), without the game's files:
so far, that an empty install isn't taken for a game, against its record
(`data/engine-record.txt`).

### The game-files test

Not yet.

### What the automated checks don't cover

Anything of the game: it doesn't run yet.

## A playthrough by hand

Nothing to play yet.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| | | | Nothing yet |
