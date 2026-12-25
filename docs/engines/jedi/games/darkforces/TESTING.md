# Dark Forces: testing

## Automated checks

### Unit tests

`tests/engines/jedi/unit/`, a file per topic, each a suite
`jedi.unit.<topic>`, on data built in the tests (never the game's files):

| Suite | What it checks |
|---|---|
| `jedi.unit.detection` | Recognising the game, by names in capitals or small letters, with and without the added opening scene's files; not taking the demo, or an install without its levels, for it; its title; Verify Game Files on a whole, a damaged and a short copy |

### The basic engine test

`jedi.engine` (`tests/engines/jedi/engine.cpp`), without the game's files:
a made-up folder is found, and starting the game says it can't be played
yet, against its record (`data/engine-record.txt`).

### The game-files test

Not yet: it comes with phase 2 ([PLAN.md](PLAN.md#phases)).

### What the automated checks don't cover

- **The listed release.** The made-up files can't have its hashes, so only
  the game's own files show that it's recognised by name, and that a file
  of it with changed contents is told.

## A playthrough by hand

The game can't be played yet. In the launcher, with a real copy:

- **Add Game...** finds "Star Wars: Dark Forces (1.0, English)", or
  "(unknown release)" for a copy with changed levels; and finds the same
  with `CUTSCENE.LST` and `LFD/GEARUP.LFD` as without them.
- The details panel says *Detection only*, with a generated icon.
- **Verify Game Files** passes; with a file taken out it names that file.
- **Play** says the game can't be played yet, and the launcher goes on.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | English, with levels a fan has changed | Linux, on a virtual screen | The list above but for *Add Game...*'s own window (`reluva --detect` found the copy with the added files and without), by scripted clicks and screenshots |
| 2026-12-25 | A stand-in for the English release: the same copy, its `DARK.GOB` padded to the release's size | The same | Found as "(1.0, English)"; Verify Game Files named `DARK.GOB`, whose contents aren't the release's, and no other of the 50 files |
