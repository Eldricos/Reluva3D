# James Bond 007: Nightfire: testing

## Automated checks

### Unit tests

`tests/engines/nightfire/unit/`, a file per topic, each a suite
`nightfire.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `nightfire.unit.detection` | Recognising the game's releases; its icon candidates, `Bond.exe` then `engine.dll`, and none for another game |
| `nightfire.unit.import` | Import Game from an install and CD 2 (a copy of its files, an image built in the test with 8.3 names in its primary tree and the long ones in its Joliet tree, as the disc has), the files left out, CD 2 alone, a plan with `engine.dll` but nothing of `bond/` saying the game's `bond` folder couldn't be read, folders refused, a path that isn't there planned as nothing, `.mds` and `.mdf` not read, Missing Content (one missing movie said in the singular, as in the plan's note) and the readme |

### The basic engine test

`nightfire.engine` (`tests/engines/nightfire/engine.cpp`), without the
game's files: a small install of its own, taken through what playing
does, against its record (`data/engine-record.txt`). Its *verify game
files* case checks Verify Game Files fails on that install without
`engine.dll`.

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
| 2026-12-25 | English 1.0 | Linux | Import planned from a retail 1.0 install, alone and with its mission movies taken out, then with disc 2's files and with its image read as an `.iso`: SafeDisc's, Wise's and EA's files left out but the readme, the 35 movies added, byte for byte from the image; Missing Content and the readme on both installs |
