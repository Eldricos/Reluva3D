# The Mystery of the Mummy: testing

## Automated checks

### Unit tests

`tests/engines/phoenixvr/unit/`, a file per topic, each a suite
`phoenixvr.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `phoenixvr.unit.detection` | Recognising the game's releases, and a Phoenix VR folder not in the table |
| `phoenixvr.unit.script` | Reading scripts (each mark, both comments, the errors) and hot spots |
| `phoenixvr.unit.vr` | The pictures' chunks, and 4X's DCT codec on blocks coded by hand |
| `phoenixvr.unit.import` | Importing from the CD's files or an install, the CD's leftovers left behind |

### The basic engine test

`phoenixvr.engine` (`tests/engines/phoenixvr/engine.cpp`), without the
game's files: a small install of its own, taken through what playing
does, against its record (`data/engine-record.txt`).

### The game-files test

Not yet.

### What the automated checks don't cover

Everything a player sees and hears: nothing of the game runs yet.

## A playthrough by hand

Not yet: the game doesn't run.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| | | | |
