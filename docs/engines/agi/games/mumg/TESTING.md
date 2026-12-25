# Mixed-Up Mother Goose: testing

## Automated checks

### Unit tests

`tests/engines/agi/unit/`, a file per topic, each a suite
`agi.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `agi.unit.canvas` | Drawing each kind of a picture's steps: slanted and very long lines, fills, each sort of pen; cels behind and in front of things, over marks on the ground and off the edges; a thing added to a picture with the outline round its feet |
| `agi.unit.code` | Reading a script's code into instructions, and printing them; code that is cut short, has unknown commands or jumps to nowhere |
| `agi.unit.detection` | Recognising an unknown release, leaving another AGI game alone; checking the files of a listed release and of an unknown one, whole, missing and damaged |
| `agi.unit.logic` | Reading a script's code and messages, whole and damaged |
| `agi.unit.picture` | Reading each kind of a picture's steps, points kept inside it, data no step takes; damaged pictures |
| `agi.unit.resources` | Reading the directories and volumes, whole and damaged |
| `agi.unit.save` | Reading each part of a saved game; damaged ones, and one of another interpreter's |
| `agi.unit.screen` | Showing a picture and its priorities; writing and clearing letters; a message's window, its place and its closing |
| `agi.unit.sound` | Reading a sound's notes, whole and damaged |
| `agi.unit.text` | Laying out messages: where lines break, and what each code stands for |
| `agi.unit.view` | Reading a view's cels, as they are and mirrored; damaged views |
| `agi.unit.words_objects` | Reading the word list and the inventory, whole and damaged |

### The basic engine test

`agi.engine` (`tests/engines/agi/engine.cpp`), without the
game's files: a small game made up in code is found and its files checked,
whole and with a volume cut short. Another is opened in the data viewer,
and each of its pages looked at. What happens is compared with its record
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
| `agi.gamedata.drawings` | Every picture, and every view's cels, are drawn as they were before (`reluva-tool agi drawings`): the pictures as compared with the original |

After a change that is meant to alter a record, make it again with
`RELUVA_GAMEDATA_UPDATE=1`, and look at the difference.

### What the automated checks don't cover

- **Anything of the real game, without a copy of it.** CI has none, so
  there the game-files test is skipped.
- **A real saved game.** `reluva-tool agi save` is tried on one by hand.
- **The original's own screen.** It's compared by hand, with DOSBox
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#comparing-with-the-original-in-dosbox)).

## A playthrough by hand

The game can't be played yet. With your own copy, check that:

- [ ] *Add Game...* finds it, as "Mixed-Up Mother Goose (English, DOS, AGI
  2.915)".
- [ ] *Verify Game Files* passes; and in a copy with `vol.2` taken out, or
  changed, names `vol.2`.
- [ ] Starting it says that it can't be played yet.
- [ ] `reluva-viewer` opens it. *Tab* goes through the pictures, views,
  sounds, scripts and words, and *Space* on the first page draws a picture
  step by step.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 25 December 2026 | English, DOS | Linux, in a window (Xvfb) | *Add Game...*; its details; *Verify Game Files* on the whole game, without `vol.2`, and with `vol.2` cut short; starting it says why it can't be played |
| 25 December 2026 | English, DOS | Linux, `reluva-tool` | `detect`; `agi resources`: 73 logics, 49 pictures, 100 views and 53 sounds, all whole |
| 25 December 2026 | English, DOS | Linux, `reluva-tool` | `agi check`: everything read to its end, 0 damaged; the cels of 4 views as pictures; `agi save` on a saved game of the original's |
| 25 December 2026 | English, DOS | Linux, `reluva-viewer` (Xvfb) | Every page of the data viewer |
| 25 December 2026 | English, DOS | Linux, against DOSBox 0.74-3 | All 49 pictures, their colours and priorities, the same pixel for pixel; cels added to them, made-up pictures, and messages ([drawing.md](systems/drawing.md#sources-and-checks), [text.md](systems/text.md#sources-and-checks)) |
