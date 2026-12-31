# Game++: testing

## Automated checks

### Unit tests

`tests/engines/gamepp/unit/`, a file per topic, each a suite
`gamepp.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `gamepp.unit.detection` | An install recognised as an unknown release, neither CD taken for one, Verify Game Files, an archive cut short |
| `gamepp.unit.rpk` | Archives read, and damaged ones refused |

`gui.unit.library_maintenance` checks the game's details, name, icon,
documents and the reasons it gives for what isn't offered.

### The basic engine test

`gamepp.engine` (`tests/engines/gamepp/engine.cpp`), without the game's
files: a small install of its own, recognised and started, which says it
can't be played yet, against its record (`data/engine-record.txt`).

### The game-files test

`gamepp.gamedata.<step>` (`tests/engines/gamepp/gamedata.cmake`), with
`RELUVA_FORCECOMMANDER` naming the game's folder, or the launcher's entry
for it; skipped without either. The records are in
`tests/engines/gamepp/data/gamedata/`, for `english-1.0`.

| Step | What it records |
|---|---|
| `release` | What the game is |
| `archives` | Every file in both archives read: how many, and a checksum of each kind's |

### What the automated checks don't cover

How the game looks in the launcher.

## A playthrough by hand

- *Add Game...* with the install's folder: the game is listed as Star
  Wars: Force Commander, version 1.0, English, with its icon.
- *Verify Game Files* passes; *Manual and Documents* opens all three.
- Started, it says the game can't be played yet, and the launcher goes on.
- *Add Game...* with the first CD, or a copy of it, finds no game.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-31 | English 1.0, an install made from the CDs | Linux, under Xvfb | Recognised, and neither CD taken for an install; listed in the launcher with its icon and details; started, it says it can't be played yet. Verify Game Files run on its own, not from the launcher: the install passes, and a speech archive missing or cut short is named. Its documents not opened |
