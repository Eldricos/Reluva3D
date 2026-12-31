# Battlegammon: testing

## Automated checks

### Unit tests

`tests/engines/director/unit/`, a file per topic, each a suite
`director.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `director.unit.detection` | Recognising the game, an unknown release of it, and no game in an empty folder |
| `director.unit.import` | Importing from the CD, its image and an install; what is asked for; what is left behind; Verify Game Files |
| `director.unit.movie_file` | The map of a movie's or a cast's file, whole, cut short and damaged |

The CD they import is made up in `tests/engines/director/install.h`.
Reading the installer's archive is tested with the shared code, in
`common.unit.archives`.

### The basic engine test

`director.engine` (`tests/engines/director/engine.cpp`), without the
game's files. So far it only checks that an empty install isn't taken for
a game, against its record (`data/engine-record.txt`).

### The game-files test

Not yet.

### What the automated checks don't cover

The real CD. The checks made on it by hand are below and on the pages of
what they checked. Nothing of the game runs yet.

## A playthrough by hand

To be written once there is something to play. What a recording of the
original should show is in the [plan](PLAN.md#risks).

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 31 December 2026 | English | Linux | Imported from the CD's image and from a copy of it, every file compared with the CD's; Verify Game Files on the import, then with files missing, cut short and overwritten, each named; the icon, details and *Start*'s message in the launcher |
