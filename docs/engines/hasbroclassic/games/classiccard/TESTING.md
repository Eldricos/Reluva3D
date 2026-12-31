# Parker Brothers Classic Card Games: testing

## Automated checks

### Unit tests

`tests/engines/hasbroclassic/unit/`, a file per topic, each a suite
`hasbroclassic.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `hasbroclassic.unit.detection` | An unknown release is recognised by its files' names, and an empty folder and the CD's root aren't; *Missing Content* tells of the movies and the music; Verify Game Files, of a whole install, a movie cut short, and another release |
| `hasbroclassic.unit.import` | The game imported from a CD, its image, an install, an install with the CD added or beside it, and an earlier import; a CD with a damaged cabinet; the board games' CD refused |

Reading the cabinets themselves is `common.unit.archives`' *installshield
5* and *import source*.

### The basic engine test

`hasbroclassic.engine` (`tests/engines/hasbroclassic/engine.cpp`), without the
game's files, against its record (`data/engine-record.txt`): a made-up CD
is imported, the result recognised and verified, then broken and verified
again.

### The game-files test

`hasbroclassic.gamedata.<step>` (`tests/engines/hasbroclassic/gamedata.cmake`),
with the game's own files
([DEVELOPMENT.md](../../../../DEVELOPMENT.md#the-game-files-test-with-your-own-copy-of-the-game)):

```sh
RELUVA_CLASSICCARD=<an install> RELUVA_CLASSICCARD_CD=<a copy of the CD, or its image's folder> ctest --test-dir build -L gamedata
```

| Step | What it runs |
|---|---|
| `release` | What the game is |
| `files` | Verify Game Files |
| `import` | The game imported from the CD, each file compared with the install's |

The records (`data/gamedata/english/`) were made on Linux from the English
CD's image and an install made from it.

### What the automated checks don't cover

Playing the game: nothing runs it yet. The launcher's own checks of it, in
`gui.unit.library_maintenance`, take its details, its icon, its name, its
controls' group and its reasons for what it doesn't offer.

## A playthrough by hand

Not yet: there's nothing to play. The checklist comes with the hosted game
([PLAN.md](PLAN.md#phases), phase 4), starting from the clicks in
[research/trial.md](research/trial.md#the-clicks).

## Last checked

31 December 2026, on Linux, with the English CD's image and an install
made from it:

- The game-files test's three steps, and an import from a copy of the
  CD's files, the same as the image's.
- In the launcher, with the install added: its icon, name and details,
  *Missing Content* telling of the movies and the music, and the readme
  offered. *Import Game...* was tried by `reluva-tool` only, not in its
  window.
