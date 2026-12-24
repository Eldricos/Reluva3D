# Star Wars Battlefront: testing

## Automated checks

### Unit tests

`tests/engines/zero/unit/`, a file per topic, each a suite
`zero.unit.<topic>`, on data built in the tests (never the game's files):

| Suite | What it checks |
|---|---|
| `zero.unit.detection` | The engine is registered, and takes no empty folder for a game |
| `zero.unit.names` | Each property name is there once and found by its hash, with its source |
| `zero.unit.ucfb` | The container: chunks, nested levels, an animation's, broken files; hashes and tags |

### The basic engine test

`zero.engine` (`tests/engines/zero/engine.cpp`), without the game's
files: so far it only checks that an empty install isn't taken for a
game, against its record (`data/engine-record.txt`).

### The game-files test

Not yet. It will take the game's folder from `RELUVA_SWBF`. Until then,
`reluva-tool zero check <folder>` reads every chunk of the game's files:
141 files, 890,423 chunks and no problems.

### What the automated checks don't cover

Everything a player would see: there's nothing to play yet.

## A playthrough by hand

Not yet.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| | | | |
