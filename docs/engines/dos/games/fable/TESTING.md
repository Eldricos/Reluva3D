# Fable: testing

## Automated checks

### Unit tests

`tests/engines/dos/unit/`, a file per topic, each a suite
`dos.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `dos.unit.detection` | The engine registered; an empty folder not taken for a game |
| `dos.unit.fable` | The import from a folder of the CD's files made in the test (the install's files, the program renamed, every top file into `CD/` in name order, not its folders), and refused for another release's `DISK.ID` or a missing file; from the CD's image, made with `tests/support/iso_writer.h`, its files taken from its sectors; the CD added to an install's import once, only Fable's; what's missing without the CD's files; Verify Game Files naming a program that isn't the release's; the machine's drives, label and program, and the `FABLE.CFG` written apart with no sound card, keeping the install's `[PROGRAM]`, or the release's without one |

The machine's parts are checked by `common.unit.dos_machine` and the
other suites [the DOS machine](../../../../common/dos/machine.md#sources-and-checks)
lists.

### The basic engine test

`dos.engine` (`tests/engines/dos/engine.cpp`), without the game's
files: an install of its own, with a DOS/4GW program built in the test
(`tests/support/le_writer.h`) as its `FABLE.EXE` and an empty `CD/`,
played through the engine as the launcher plays it, on a headless
system. The program sets mode 13h, fills its screen with a colour it
sets, says "done" and ends with error 3; the record
(`data/engine-record.txt`) holds the engine's message, with what the
program said, the screen's size, a frame shown, the system's pointer
shown again, and the settings written.

### The game-files test

With your own copy, as Reluva imports it (the install, with the CD's
files in `CD/`):

```bash
RELUVA_FABLE=<the game's folder> ctest --test-dir build -R dos.fable
```

`tests/engines/dos/gamedata-fable.cmake`, a step each; each play step
runs a script of `tests/engines/dos/scripts/fable/` with
`reluva-tool dos play`, and checks the settings written apart name no
sound card. The records are in `tests/engines/dos/data/gamedata/1.00E/`:
each step's output's checksum, which holds every picture's.

| Step | What it plays |
|---|---|
| `release` | The release detected |
| `title` | The logos, the story's pages, the title menu |
| `new-game` | New Game, by the mouse; the first scene; a click moving the talk on; the game's pointer drawn under the host's |
| `keys` | Down on the title menu, through the game's own keyboard handler |
| `restore` | Restore Game's panel, by the mouse |

Each takes about 15 seconds; the pictures are left in
`build/gamedata/dos.fable/<step>/`.

### What the automated checks don't cover

- **Sound**, which the game doesn't have yet.
- **A whole playthrough**, past the first talk (which a chosen reply
  stalls), saving and restoring.
- **The window**: its scaling, the pointer over it, focus lost and
  back, quitting from the window.

## A playthrough by hand

None yet. To check by hand: import the game from its CD, play from the
title menu into the first scene, walk, and let the talk go on; quit
from the window and see it asks.

## Last checked

December 2026: the game-files test's steps, on the English 1.00E CD and
its install, headless.
