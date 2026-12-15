# Battleship: Surface Thunder: testing

## Automated checks

### Unit tests

`tests/engines/surfacethunder/unit/`, a file per topic, each a suite
`surfacethunder.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `surfacethunder.unit.mgf` | Reading made-up MGF archives, with and without padding, and refusing damaged ones |
| `surfacethunder.unit.detection` | Recognising the release, and importing a made-up CD (an InstallShield 5 cabinet and its `RESOURCE` folder), an install, and both side by side |

### The basic engine test

`surfacethunder.engine` (`tests/engines/surfacethunder/engine.cpp`), without the
game's files: a small install of its own, taken through what playing
does, against its record (`data/engine-record.txt`).

### The game-files test

<!-- Once it has one: with your own copy of the game, what it runs and
what its records hold. See docs/DEVELOPMENT.md, "Engine tests". -->
Not yet.

### What the automated checks don't cover

<!-- What only a person playing can check. -->
The hosted program has no automated test yet: it needs the game's files,
so it will be the game-files test's.

## A playthrough by hand

<!-- A checklist of what to try, in the order a player meets it. -->

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English 1.0 | Linux | `reluva-tool import` from a copy of the CD: the 15 installed files byte for byte as setup installed them, and the `RESOURCE` archives |
| December 2026 | English 1.0 | Linux | `reluva-tool surfacethunder run` on the import: the intro movies, Escape skipping them, the main menu, and Classic's menus to the ship-placement board, by clicks at set frames; the frames looked at ([running.md](systems/running.md)) |
