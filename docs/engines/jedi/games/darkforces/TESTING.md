# Dark Forces: testing

## Automated checks

### Unit tests

`tests/engines/jedi/unit/`, a file per topic, each a suite
`jedi.unit.<topic>`, on data built in the tests (never the game's files):

| Suite | What it checks |
|---|---|
| `jedi.unit.archives` | The `.gob` and `.lfd` archives, whole, cut short at each byte and damaged; the order a file is looked for in; archives left on the CD |
| `jedi.unit.detection` | Recognising the game, by names in capitals or small letters, with and without the added opening scene's files; not taking the demo, or an install without its levels, for it; its title; Verify Game Files on a whole copy, a damaged one, one with a file missing, and one with an archive cut short |
| `jedi.unit.pictures` | Textures, sprites, the cut scenes' pictures, fonts, palettes and sounds: each as it should come out, cut short at each byte, and damaged |
| `jedi.unit.texts` | How lines and numbers are read; levels, objects, scripts, goals, models, paths, messages and lists: each as it should come out, wrong in ways the game would stop at, and damaged |

### The basic engine test

`jedi.engine` (`tests/engines/jedi/engine.cpp`), without the game's files:
a made-up folder is found, and starting the game says it can't be played
yet, against its record (`data/engine-record.txt`).

### The game-files test

`tests/engines/jedi/gamedata.cmake`, a ctest test per step, skipped
without the game: `RELUVA_DARKFORCES` names its folder, or the launcher
has it ([DEVELOPMENT.md](../../../../DEVELOPMENT.md#engine-tests)).

| Step | What it checks |
|---|---|
| `jedi.gamedata.release` | Which release it is |
| `jedi.gamedata.formats` | Every file of the kinds Reluva reads, in all the archives, read to its end: how many of each kind, and a checksum of what they hold |

There's no record in the repository yet. A record is kept for a release,
and the copy at hand is of none: its levels are changed. To keep one of a
copy of your own, outside the repository, name a folder for it in
`RELUVA_GAMEDATA_RECORDS`, and run once with `RELUVA_GAMEDATA_UPDATE=1`.

### What the automated checks don't cover

- **The listed release.** The made-up files can't have its hashes, so only
  the game's own files show that it's recognised by name, and that a file
  of it with changed contents is told.

- **The data viewer's pages.** They're looked at by hand:
  `reluva-viewer`, or `reluva-tool jedi page <install> <page> <out.png>`.

## A playthrough by hand

The game can't be played yet. In the launcher, with a real copy:

- **Add Game...** finds "Star Wars: Dark Forces (1.0, English)", or
  "(unknown release)" for a copy with changed levels; and finds the same
  with `CUTSCENE.LST` and `LFD/GEARUP.LFD` as without them.
- The details panel says *Detection only*, with a generated icon.
- **Verify Game Files** passes; with a file taken out, or cut short, it
  names that file.
- **Play** says the game can't be played yet, and the launcher goes on.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | English, with levels a fan has changed | Linux, on a virtual screen | The list above but for *Add Game...*'s own window (`reluva --detect` found the copy with the added files and without), by scripted clicks and screenshots |
| 2026-12-25 | A stand-in for the English release: the same copy, its `DARK.GOB` padded to the release's size | The same | Found as "(1.0, English)"; Verify Game Files named `DARK.GOB`, whose contents aren't the release's, and no other of the 50 files |
| 2026-12-25 | English, with levels a fan has changed; and the same without the files added to it | Linux, `reluva-tool` | Every file of the kinds read (`formats`), none refused, 40 `FILM` and 55 `GMD` left; each page of the viewer drawn (`page`) and looked at, on some of its files; `reluva-viewer` run on a virtual screen, its pages turned and a sound played; Verify Game Files' own check on a copy with `SOUNDS.GOB` and `JABBA1.LFD` cut short and `PIT.LFD` taken out, which names the three |
