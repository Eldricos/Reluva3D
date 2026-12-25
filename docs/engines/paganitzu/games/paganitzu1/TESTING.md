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

### The rules against the original

Reluva doesn't play the part yet. What its pages say of the rules was
checked by a script that isn't in the repository: it makes up a saved game,
loads it in the original (1.01, in DOSBox), presses keys, saves again, and
looks for the same game among those a model of the rules passes through.
All 815 words of a saved game are compared, but for what only shows (words
808 and 809, the water's) and what's left over from before in unused places.

| What was tried | Runs |
|---|---|
| Each of the 20 rooms, started again and left alone | 20 |
| Spiders in corridors, bends, dead ends and the open; trapped ones | 5 |
| Al against each thing he can meet, boulders, water, spikes at 3 and 8 rows, the end of a row | 9 |
| Inscriptions, pads, the wig, the pipe, room 16's walls, room 17's light | 19 |
| Deaths by a spider, a snake, spikes 2 rows below and a wall; the last life | 6 |
| Leaving a room, room 20's points, the shut way out | 5 |
| Codes | 4 |

All agreed. Five were judged by the screen, the score and lives alone, or the
`PAGA1.TMP` the game leaves: room 20's points, the last life, and two of the
codes. Spikes 1 row below were only watched, as there
[the original hangs](../../systems/creatures.md#slips-in-the-original).

Phase 4's own check, the same keys in Reluva and in the original, will
replace these.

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
| 25 December 2026 | 1.01 | Linux | [The rules](#the-rules-against-the-original), as the pages have them, against the original in DOSBox |
