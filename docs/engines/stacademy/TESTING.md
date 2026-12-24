# Star Trek: Starfleet Academy: testing

## Automated checks

### Unit tests

`tests/engines/stacademy/unit/`, a file per topic, each a suite
`stacademy.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `stacademy.unit.detection` | Recognising the game's releases |

### The basic engine test

`stacademy.engine` (`tests/engines/stacademy/engine.cpp`), without the
game's files: a small install of its own, taken through what playing
does, against its record (`data/engine-record.txt`).

### The game-files test

Not yet.

### What the automated checks don't cover

The game itself: nothing of it runs yet.

## A playthrough by hand

To be written once the game runs.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| None yet | | | |
