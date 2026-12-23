# The Crystal Key: testing

## Automated checks

### Unit tests

`tests/engines/ishell/unit/`, a file per topic, each a suite
`ishell.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `ishell.unit.controls` | The controls, as bound by default and by the player, and while typing |
| `ishell.unit.detection` | Recognising the game's releases |
| `ishell.unit.documents` | Reading the archive and the documents, whole and damaged |
| `ishell.unit.import` | Importing from two CDs, from images, and from an install; what is asked for |
| `ishell.unit.panorama` | Reading a made-up scene, looking around in it, its limits and hot spots |
| `ishell.unit.runtime` | Cookies, regions, tables; conditions, loops and lists; the mouse, clocks and documents inside documents, on made-up titles |

QuickTime's files are tested with the shared code, in
`common.unit.quicktime` and `common.unit.audio`.

### The basic engine test

`ishell.engine` (`tests/engines/ishell/engine.cpp`), without the
game's files: against its record (`data/engine-record.txt`).

### The game-files test

Not yet: it comes with the game's playing.

### What the automated checks don't cover

Anything on the real CDs. The checks made on them by hand are recorded
on the pages of what they checked.

## A playthrough by hand

To come with the game's playing.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 23 December 2026 | English 1.1 | Linux | Imported from both CDs' images; every movie decoded |
| 23 December 2026 | English 1.1 | Linux, `reluva-tool ishell play` | The logos, the main menu, the intro, the credits, quitting |
| 23 December 2026 | English 1.1 | Linux, `reluva-tool ishell play` | Every hot spot of the five worlds clicked from its node; the first world walked from the ship to the gate house |
