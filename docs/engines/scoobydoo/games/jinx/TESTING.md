# Scooby-Doo! Jinx at the Sphinx: testing

## Automated checks

### Unit tests

`tests/engines/scoobydoo/unit/`, a file per topic, each a suite
`scoobydoo.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `scoobydoo.unit.detection` | Recognising the game in a folder it runs from, by its files' names; not the program alone, nor the CD's root |
| `scoobydoo.unit.mmfw` | MMFW resource files built in the test: the header, the names and times, an entry's bytes, the checksum (and its value for `123456789`), and files that are refused |
| `scoobydoo.unit.import` | Importing from a copy of the CD, an install with the CD added, and the CD's image: which files go where, and what the notes say |

### The basic engine test

`scoobydoo.engine` (`tests/engines/scoobydoo/engine.cpp`), without the
game's files: a small install of its own, taken through what playing
does, against its record (`data/engine-record.txt`).

### The game-files test

<!-- Once it has one: with your own copy of the game, what it runs and
what its records hold. See docs/DEVELOPMENT.md, "Engine tests". -->
Not yet.

### What the automated checks don't cover

<!-- What only a person playing can check. -->
Running the game's own program, which the shared stand-ins' tests
(`common.unit.windows_more`, `common.unit.video`) cover only in part.
With an import of a complete CD,
`reluva-tool scoobydoo run <game folder> -shots <folder>` says how far it
gets and saves the frames it draws, and `reluva-tool scoobydoo play`
plays it as the engine does, with input at set times
([systems/running.md](systems/running.md#playing-it)).

## A playthrough by hand

<!-- A checklist of what to try, in the order a player meets it. -->

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| | | | |
