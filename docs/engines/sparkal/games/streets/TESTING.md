# Streets of SimCity: testing

## Automated checks

### Unit tests

`tests/engines/sparkal/unit/`, a file per topic, each a suite
`sparkal.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `sparkal.unit.detection` | Recognising the game's releases: an unknown release by its files' names, in any case; the program without the CD's data isn't the game |
| `sparkal.unit.sc2` | The cities, from one built in the test: its name, labels, heights, water and buildings; runs of each kind unpacked; damaged files refused (a wrong header or length, a chunk cut short or of the wrong size, a run of 0, a needed chunk missing), and a chunk it doesn't know kept |
| `sparkal.unit.import` | Importing: from the CD, from an install with the CD added after (the install's files kept), from both side by side, what each note says is missing, and a folder with neither |

### The basic engine test

`sparkal.engine` (`tests/engines/sparkal/engine.cpp`), without the
game's files: a small CD of its own, imported and recognised, then the
data viewer on it (a city that doesn't read, one that does with the
mouse on a tile, each layer), its screens' hashes against its record
(`data/engine-record.txt`).

### The game-files test

<!-- Once it has one: with your own copy of the game, what it runs and
what its records hold. See docs/DEVELOPMENT.md, "Engine tests". -->
Not yet.

### What the automated checks don't cover

<!-- What only a person playing can check. -->

## A playthrough by hand

<!-- A checklist of what to try, in the order a player meets it. -->

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-15 | English 1.0 | Linux | Recognised; imported from the CD, and from the CD with an install: 978 files each, every one the CD's |
| 2026-12-15 | English 1.0 | Linux | Every city read by `reluva-tool sparkal city`; the viewer's cities page drawn on them, headless, and looked at |
