# Battlegammon: testing

## Automated checks

### Unit tests

`tests/engines/director/unit/`, a file per topic, each a suite
`director.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `director.unit.detection` | That the engine is there, and takes no empty folder for a game |

### The basic engine test

`director.engine` (`tests/engines/director/engine.cpp`), without the
game's files. So far it only checks that an empty install isn't taken for
a game, against its record (`data/engine-record.txt`).

### The game-files test

Not yet.

### What the automated checks don't cover

Nothing of the game runs yet.

## A playthrough by hand

To be written once there is something to play. What a recording of the
original should show is in the [plan](PLAN.md#risks).

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| | | | |
