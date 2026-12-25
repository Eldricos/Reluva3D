# Carmen Sandiego: testing

## Automated checks

### Unit tests

`tests/engines/carmen/unit/`, a file per topic, each a suite
`carmen.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `carmen.unit.detection` | Finding a made-up release; not finding it without one of its files, nor taking it for a known one; what the known releases say of themselves; Verify Game Files naming what's missing or damaged |
| `carmen.unit.pages` | The data viewer's pages from a made-up game: each key changing what's shown, texts cut into lines, sounds starting and stopping |
| `carmen.unit.pictures` | A picture in each of the five packings, and cut short or damaged; shapes; palettes and sets; the colours shown |
| `carmen.unit.program` | The font and a text from a made-up packed program; damaged ones refused |
| `carmen.unit.resources` | A resource file, with any byte of it wrong; texts written out with the dictionary and names; places whole, and with each part missing or wrong; what each resource of a made-up game is taken for |
| `carmen.unit.sounds` | The speaker's notes by how often their wave rises, digitised sounds, a tune, AdLib's instruments; damaged ones |

Unpacking a program is checked by `common.unit.dos_programs`.

### The basic engine test

`carmen.engine` (`tests/engines/carmen/engine.cpp`), without the game's
files, against its record (`data/engine-record.txt`): a made-up install is
found, and one of a release Reluva doesn't know is refused, saying so.

### The game-files test

```sh
RELUVA_CARMEN=/path/to/carmen ctest --test-dir build -R '^carmen\.gamedata' --output-on-failure
```

| Step | What it does |
|---|---|
| `release` | Recognises the release (`reluva-tool detect`), and verifies its files (`reluva-tool verify`) |
| `program` | The program's texts and its font (`reluva-tool carmen texts`, `carmen font`) |
| `resources` | Every resource read to its exact end (`reluva-tool carmen check`) |
| `viewer` | The data viewer's pages: a place, three pictures, a list of texts and the sounds (`reluva-tool carmen page`) |

### What the automated checks don't cover

Everything about playing the game, so far. How the sounds sound, in the
data viewer.

## A playthrough by hand

Not yet: the game doesn't run. The order a player meets things in is in
[PLAN.md](PLAN.md#how-a-game-goes).

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | 1.1 | Linux, on a virtual screen | In Reluva's launcher, by sent clicks: Add Game on the game's folder, and on one without a file, which isn't taken; its name, drawn icon and details; Start, which says it can't be played yet; Verify Game Files whole, and with one file away and one changed near its middle, both named. Not by a person |
| 2026-12-25 | 1.1 | Linux, on a virtual screen | The data viewer, by sent keys: each page shown, moved through and left, and a speaker sound started, with no sound output to hear it on. Every picture looked at, as `carmen extract` writes them. Not by a person |
