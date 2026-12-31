# Mysterious Journey II: testing

## Automated checks

### Unit tests

`tests/engines/lithtech/unit/`, a file per topic, each a suite
`lithtech.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `lithtech.unit.detection` | Recognising the game's releases, an unknown one, and not another LithTech game |

### The basic engine test

`lithtech.engine` (`tests/engines/lithtech/engine.cpp`), without the
game's files: a folder with files of the same names is recognised, and
running it says the game can't be played yet. What happens is checked
against its record (`data/engine-record.txt`).

### The launcher's tests

`tests/gui/library_maintenance.cpp` lists the game with the rest: its
name, details, readme and icon, and why Continue Game, pause and the frame
cap aren't offered.

### The game-files test

Not yet.

### What the automated checks don't cover

- **The release's signatures:** checked by hand, on an installed copy
  (below).

## A playthrough by hand

Not yet: the game isn't played.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 31 December 2026 | English 1.01 | Linux | An installed copy is recognised (`reluva-tool detect`); the launcher lists it with its icon and details, and says it can't be played when started |
