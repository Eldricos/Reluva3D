# Mini Golf Master 2: testing

## Automated checks

### Unit tests

`tests/engines/lithtech/unit/`, a file per topic, each a suite
`lithtech.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `lithtech.unit.detection` | The engine is there, and takes an empty folder for no game |

### The basic engine test

`lithtech.engine` (`tests/engines/lithtech/engine.cpp`), without the
game's files: against its record (`data/engine-record.txt`).

### The game-files test

Not yet: it comes with the game's playing.

### What the automated checks don't cover

Anything of the game's own. The checks made on its files by hand are
recorded on the pages of what they checked.

## A playthrough by hand

To come with the game's playing.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 31 December 2026 | English | Linux | The game's own program in the x86 emulator, by a throwaway host: the menus, the nine holes of Wood Ridge A loaded and drawn, a putt by keyboard and by mouse |
