# Paganitzu Part 1: testing

## Automated checks

### Unit tests

`tests/engines/paganitzu/unit/`, a file per topic, each a suite
`paganitzu.unit.<topic>`, on data built in the tests (never the game's
files). They cover all three parts:

| Suite | What it checks |
|---|---|
| `paganitzu.unit.detection` | The table of releases; what each file of them holds; an unknown release; the three parts in one folder; *Verify Game Files* naming a missing file and a damaged one |
| `paganitzu.unit.pictures` | Memory saved by BASIC; tiles for EGA and CGA; rooms, their tables and each part's tiles; picture libraries; each cut short or damaged |
| `paganitzu.unit.texts` | Messages; `DRAW` and the font; saved games and high scores; each part's sounds |

### The basic engine test

`paganitzu.engine` (`tests/engines/paganitzu/engine.cpp`), without the
game's files: a made-up folder of each part, recognised, checked and
started, and gone through in the data viewer, against its record
(`data/engine-record.txt`). Starting one says that it can't be played yet.

### The game-files test

`tests/engines/paganitzu/gamedata.cmake`, once for each part, with a
player's copy:

```bash
RELUVA_PAGANITZU1=/path/to/part1 ctest --test-dir build -R paganitzu1.gamedata
```

`RELUVA_PAGANITZU2` and `RELUVA_PAGANITZU3` are the other parts' folders.

| Step | What it checks |
|---|---|
| `release` | Which release it is |
| `files` | Every numbered file reads, with a checksum of what's in it (`reluva-tool paganitzu files`) |
| `screens` | Every room and message, drawn for EGA and CGA (`reluva-tool paganitzu screens`) |
| `sounds` | Every sound (`reluva-tool paganitzu sounds`) |

Records are kept of 1.01 and 1.02 of Part 1, and 1.02 of Parts 2 and 3.

### What the automated checks don't cover

A known release's hashes, which only the game's own files match: check
them by hand, as below.

## A playthrough by hand

The game can't be played yet. With a copy of the part:

- [ ] `reluva-tool detect <folder>` names the part and its version.
- [ ] *Add Game...* takes the folder, and the list shows the part's name,
  version and language.
- [ ] `reluva-viewer <folder>` shows the rooms, the pictures, the messages
  and the sounds.
- [ ] *Verify Game Files* passes, and names a file that is taken away or
  cut short.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 25 December 2026 | 1.01 and 1.02 | Linux, in a window (Xvfb) | `reluva-tool detect`; *Add Game...* on each, listed with its name; the details panel; with 1.01, Start, which says it can't be played yet; with 1.02, *Verify Game Files* |
| 25 December 2026 | 1.01 and 1.02 | Linux | Every file of both against the table of releases |
| 25 December 2026 | 1.01 | Linux | Its 20 rooms against the original's in DOSBox, two of them in CGA too; a message, the digits and a story screen; the data viewer, in a window (Xvfb) |
| 25 December 2026 | 1.01 and 1.02 | Linux | The game-files test |
