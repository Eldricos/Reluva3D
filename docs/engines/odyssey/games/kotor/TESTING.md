# Knights of the Old Republic: testing

## Automated checks

### Unit tests

`tests/engines/odyssey/unit/`, a file per topic, each a suite
`odyssey.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `odyssey.unit.detection` | The engine is registered, and takes no empty folder for a game |

### The basic engine test

`odyssey.engine` (`tests/engines/odyssey/engine.cpp`), without the game's
files: so far it only checks that an empty install isn't taken for a
game, against its record (`data/engine-record.txt`).

### The game-files test

Not yet. It will take the game's folder from `RELUVA_KOTOR`.

### What the automated checks don't cover

Everything a player would see: there's nothing to play yet.

## A playthrough by hand

Not yet.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| | | | |
