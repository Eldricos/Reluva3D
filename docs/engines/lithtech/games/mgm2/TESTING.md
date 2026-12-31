# Mini Golf Master 2: testing

## Automated checks

### Unit tests

`tests/engines/lithtech/unit/`, a file per topic, each a suite
`lithtech.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `lithtech.unit.detection` | The game found by an install's folder and by `Game` in it; an empty folder, and one without the archive, taken for no game |
| `lithtech.unit.import` | The import from an install, the CD's installer, and images of bare and of raw sectors; a copy that lacks a file; a damaged installer; another game's |
| `lithtech.unit.rez_archive` | The archive's folders and files; one cut short at every byte, with every byte changed, or with a folder inside itself |

### The basic engine test

`lithtech.engine` (`tests/engines/lithtech/engine.cpp`), without the
game's files: a made-up install recognised, imported and verified, whole
and with files missing and damaged, against its record
(`data/engine-record.txt`).

### The game-files test

Not yet: it comes with the game's playing.

### What the automated checks don't cover

Anything of the game's own. The checks made on its files by hand are
recorded on the pages of what they checked.

## A playthrough by hand

To come with the game's playing.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 31 December 2026 | English | Linux | The game's own program in the x86 emulator, by a throwaway host: the menus, the nine holes of Wood Ridge A loaded and drawn, a putt by keyboard and by mouse |
| 31 December 2026 | English | Linux | With `reluva-tool`: the CD's image and the install each found, imported and verified, every imported file the same as the install's; a changed byte and a missing file named. The game's own program, by the throwaway host, played the first two holes from the import |
