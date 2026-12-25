# Commander Keen 1: Marooned on Mars: testing

## Automated checks

### Unit tests

`tests/engines/keen/unit/`, a file per topic, each a suite
`keen.unit.<topic>`, on data built in the tests (never the games' files).
They cover all five games:

| Suite | What it checks |
|---|---|
| `keen.unit.detection` | Recognising each game, alone and with others; an unknown release; what Verify Game Files says of missing, changed and cut files |
| `keen.unit.import` | Importing each game from the CD's folders, with its own files alone |

Unpacking the program is tested with the shared code, in
`common.unit.lzexe`, and choosing one of a CD's games in
`common.unit.files`.

### The basic engine test

`keen.engine` (`tests/engines/keen/engine.cpp`), without the games' files:
a made-up CD of the five, each imported, recognised, verified and started,
against its record (`data/engine-record.txt`).

### The game-files test, with your own copy of the game

Name a folder with the game in it, alone or with others as on the CD:

```bash
RELUVA_KEEN1=/path/to/the/folder ctest --test-dir build -R keen.keen1.gamedata
```

| Step | What it does |
|---|---|
| `release` | What the game is, and each of its 31 files against the release's |
| `import` | Imports it into a folder of its own, where it's found alone and whole |
| `damaged` | Spoils a copy three ways (a file missing, one changed, the program changed) and checks that Verify Game Files names each |

Its records are in `tests/engines/keen/data/gamedata/keen1-1.31/`.

### What the automated checks don't cover

The launcher's own windows, and the CD itself: its files were at hand as
copies.

## A playthrough by hand

To come with the game's playing. Until then, in the launcher:

1. *Import Game...* on the folder holding the CD's two folders: the window
   lists five games. Choose *Marooned on Mars* and import it.
2. Its details show version 1.31, English, and that it's recognised only.
3. *Verify Game Files* finds nothing wrong; with a file taken out of the
   game's folder, it names that file.
4. Starting it says that it can't be played yet, and returns to the launcher.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 25 December 2026 | English 1.31 | Linux (x86-64, GCC) | The game-files test; in the launcher, listed for import with the other four, and not importable from a folder lacking some of its files |
