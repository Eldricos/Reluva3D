# The Haunting of Majesty Manor: testing

## Automated checks

### Unit tests

`tests/engines/tgb/unit/`, a file per topic, each a suite
`tgb.unit.<topic>`, on data built in the tests (never the game's files):

| Suite | What it checks |
|---|---|
| `tgb.unit.detection` | The engine is there, and doesn't take an empty folder for a game |
| `tgb.unit.import` | Importing from an installer, a CD's image and an install; other games' installers; a file that comes out damaged; Verify Game Files; the list of the release's files |

### The basic engine test

`tgb.engine` (`tests/engines/tgb/engine.cpp`), without the game's files:
so far, that an empty install isn't taken for a game, against its record
(`data/engine-record.txt`).

### The game-files test

Not yet.

### What the automated checks don't cover

- Anything of the game: it doesn't run yet.
- The import of the real CD. By hand, `reluva-tool import <folder>
  <new folder>` does what *Import Game...* does.
- The launcher's file dialogs.

## A playthrough by hand

Nothing to play yet.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English, one CD | Linux | `reluva-tool import` from the CD's image, a copy of the CD and an unpacked folder. In the launcher: the icon and details, Verify Game Files on a whole copy and on one with a file missing and one damaged, and the message on starting |
