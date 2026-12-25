# Avoid the Noid: testing

## Automated checks

### Unit tests

`tests/engines/noid/unit/`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `noid.unit.detection` | Recognising a made-up install, and Verify Game Files naming what's missing or damaged |
| `noid.unit.packed` | Unpacking files and banks of each kind, and refusing damaged ones |

### The basic engine test

`noid.engine` (`tests/engines/noid/engine.cpp`), without the game's files: a
made-up install is found, checked, unpacked and started, against its record
(`data/engine-record.txt`).

### The game-files test

```sh
RELUVA_NOID=/path/to/noid ctest --test-dir build -R '^noid\.gamedata' --output-on-failure
```

| Step | What it checks |
|---|---|
| `release` | Recognising the release |
| `files` | Every file, and the size and CRC-32 of what each packed one holds |

### What the automated checks don't cover

How the launcher shows it. There's no game to play yet.

## A playthrough by hand

- [ ] Add the game's folder: its name, version and details show, with an
      icon the launcher draws.
- [ ] Verify Game Files passes. With a file renamed, it names it.
- [ ] Start it: it says it can't be played yet.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | 1.1 | Linux | In code, on a copy: each of the 32 files deleted, cut short, and changed in four places. Verify Game Files named it every time |
| 2026-12-25 | 1.1 | Linux, on a virtual screen | In Reluva's window, by sent clicks: its name, icon and details; what Start says; Verify Game Files on a whole copy, and on one with a file missing and one damaged. Not checked: Add Game's own dialog, or by a person |
