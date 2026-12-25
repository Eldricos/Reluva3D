# Mixed-Up Mother Goose: testing

## Automated checks

### Unit tests

`tests/engines/agi/unit/`, a file per topic, each a suite
`agi.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `agi.unit.detection` | Recognising an unknown release, leaving another AGI game alone; checking the files of a listed release and of an unknown one, whole, missing and damaged |
| `agi.unit.logic` | Reading a script's code and messages, whole and damaged |
| `agi.unit.resources` | Reading the directories and volumes, whole and damaged |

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

Not yet: it comes with the readers for the rest of the files
([PLAN.md](PLAN.md#phases)).

### What the automated checks don't cover

- **The listed release itself.** Its files can't be in the repository, so
  recognising them is checked by hand.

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
