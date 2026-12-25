# Carmen Sandiego: testing

## Automated checks

### Unit tests

`tests/engines/carmen/unit/`, a file per topic, each a suite
`carmen.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `carmen.unit.detection` | The engine is there, and doesn't take an empty folder for a game |

### The basic engine test

`carmen.engine` (`tests/engines/carmen/engine.cpp`), without the game's
files, against its record (`data/engine-record.txt`). So far it checks
only that an empty folder isn't taken for a game.

### The game-files test

Not yet. It will be run with `RELUVA_CARMEN` set to the folder of your own
copy ([PLAN.md](PLAN.md#phases)).

### What the automated checks don't cover

Everything about the game itself, so far.

## A playthrough by hand

Not yet: the game doesn't run. The order a player meets things in is in
[PLAN.md](PLAN.md#how-a-game-goes).

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
