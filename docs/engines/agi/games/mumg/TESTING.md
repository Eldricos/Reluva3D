# Mixed-Up Mother Goose: testing

## Automated checks

### Unit tests

`tests/engines/agi/unit/`, a file per topic, each a suite
`agi.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `agi.unit.code` | Reading a script's code into instructions, and printing them; code that is cut short, has unknown commands or jumps to nowhere |
| `agi.unit.detection` | Recognising an unknown release, leaving another AGI game alone; checking the files of a listed release and of an unknown one, whole, missing and damaged |
| `agi.unit.logic` | Reading a script's code and messages, whole and damaged |
| `agi.unit.picture` | Reading each kind of a picture's steps, points kept inside it, data no step takes; damaged pictures |
| `agi.unit.resources` | Reading the directories and volumes, whole and damaged |
| `agi.unit.save` | Reading each part of a saved game; damaged ones, and one of another interpreter's |
| `agi.unit.sound` | Reading a sound's notes, whole and damaged |
| `agi.unit.view` | Reading a view's cels, as they are and mirrored; damaged views |
| `agi.unit.words_objects` | Reading the word list and the inventory, whole and damaged |

### The basic engine test

`agi.engine` (`tests/engines/agi/engine.cpp`), without the
game's files: a small game made up in code is found and its files checked,
whole and with a volume cut short, against its record
(`data/engine-record.txt`).

### The launcher's tests

`tests/gui/library_maintenance.cpp` lists the game with the rest: its
details, its name, its icon's file, its controls, and the reasons it gives
for what it can't do yet.

### The game-files test

`tests/engines/agi/gamedata.cmake` runs `reluva-tool` on your own copy, and
compares what it prints with the records in
`data/gamedata/mumg-english-dos-2.915/`. Each record has only a checksum
and a line of counts.

```bash
RELUVA_MUMG="$HOME/Games/Mother Goose" ctest --test-dir build -R agi.gamedata
```

| Step | What it checks |
|---|---|
| `agi.gamedata.release` | The game is found, as the release it is |
| `agi.gamedata.files` | Every script, picture, view, sound, word and item is read to its end, and as what it was read before (`reluva-tool agi check`) |

After a change that is meant to alter a record, make it again with
`RELUVA_GAMEDATA_UPDATE=1`, and look at the difference.

### What the automated checks don't cover

- **Anything of the real game, without a copy of it.** CI has none, so
  there the game-files test is skipped.
- **A real saved game.** `reluva-tool agi save` is tried on one by hand.

## A playthrough by hand

The game can't be played yet. With your own copy, check that:

- [ ] *Add Game...* finds it, as "Mixed-Up Mother Goose (English, DOS, AGI
  2.915)".
- [ ] *Verify Game Files* passes; and in a copy with `vol.2` taken out, or
  changed, names `vol.2`.
- [ ] Starting it says that it can't be played yet.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 25 December 2026 | English, DOS | Linux, in a window (Xvfb) | *Add Game...*; its details; *Verify Game Files* on the whole game, without `vol.2`, and with `vol.2` cut short; starting it says why it can't be played |
| 25 December 2026 | English, DOS | Linux, `reluva-tool` | `detect`; `agi resources`: 73 logics, 49 pictures, 100 views and 53 sounds, all whole |
| 25 December 2026 | English, DOS | Linux, `reluva-tool` | `agi check`: everything read to its end, 0 damaged; the cels of 4 views as pictures; `agi save` on a saved game of the original's |
