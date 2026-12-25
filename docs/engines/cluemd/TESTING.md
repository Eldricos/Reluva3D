# Clue: Master Detective: testing

## Automated checks

### Unit tests

`tests/engines/cluemd/unit/`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `cluemd.unit.detection` | Recognising a made-up install, its names in either case; that no other engine takes its folder, nor it the 1998 Clue's; and Verify Game Files naming what's missing, damaged or cut short |

### The basic engine test

`cluemd.engine` (`tests/engines/cluemd/engine.cpp`), without the game's
files: a made-up install is found and started, against its record
(`data/engine-record.txt`). For now, starting it says that the game can't be
played yet.

### The game-files test

```sh
RELUVA_CLUEMD=/path/to/clue ctest --test-dir build -R '^cluemd\.gamedata' --output-on-failure
```

| Step | What it does |
|---|---|
| `release` | Recognises the release, and checks every file Reluva needs |

### What the automated checks don't cover

The launcher's window: how the game's entry, icon and details look there.

## A playthrough by hand

- [ ] Add the game's folder: its name, icon and details show, and no other
      game is offered for it.
- [ ] Verify Game Files says that nothing is wrong.
- [ ] Rename `CARDS.EGA`: Verify Game Files names it.
- [ ] Play it: a message says that it can't be played yet, and the launcher
      goes on.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | English | Linux, on a virtual screen | The game's entry, already in the launcher's settings: its name, icon and details, Start's message, and Verify Game Files. By `reluva-tool`: finding the game, and naming a file that's missing, cut short, or has one byte changed. Not checked: the Add Game window |
