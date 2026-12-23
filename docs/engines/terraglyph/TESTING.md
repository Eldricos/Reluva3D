# TerraGlyph: testing

## Automated checks

### Unit tests

`tests/engines/terraglyph/unit/`, a file per topic, each a suite
`terraglyph.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `terraglyph.unit.detection` | The game found by its files' names as an unknown release, and `Scooby.exe` without `object.ini` (Jinx at the Sphinx's, say) not taken for it |
| `terraglyph.unit.import` | Importing from a copy of the CD, its image, and an install with the CD added: what goes where, what stays behind, and a CD copy without `phantom.cd` taken only as an install |

### The basic engine test

`terraglyph.engine` (`tests/engines/terraglyph/engine.cpp`), without the
game's files: a small install of its own, taken through what playing
does, against its record (`data/engine-record.txt`).

### The game-files test

<!-- Once it has one: with your own copy of the game, what it runs and
what its records hold. See docs/DEVELOPMENT.md, "Engine tests". -->
Not yet.

### What the automated checks don't cover

The game doesn't run yet, so nothing of its play is checked.

## A playthrough by hand

Not yet: the game doesn't run.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English, GSP CD | Linux | `reluva-tool import` on the CD's image, and `reluva-tool detect` on the result: the English release found |
