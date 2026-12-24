# Star Wars Battlefront: testing

## Automated checks

### Unit tests

`tests/engines/zero/unit/`, a file per topic, each a suite
`zero.unit.<topic>`, on data built in the tests (never the game's files):

| Suite | What it checks |
|---|---|
| `zero.unit.catalog` | What files hold, listed by kind and name, and which of two with one name is found |
| `zero.unit.detection` | The engine is registered, and takes no empty folder for a game |
| `zero.unit.import` | Import from copies and images of three made-up CDs, all at once or one by one, and from an install; what's missing; Verify Game Files |
| `zero.unit.maps` | Settings, skies, classes, worlds, what grows, patches of grass and leaves, how water looks, and ground with its textures' shares, holes, water, heights and coarse copy |
| `zero.unit.models` | Models that bend and that don't, skeletons, animations and their hash |
| `zero.unit.names` | Each property name is there once and found by its hash, with its source |
| `zero.unit.textures` | A pixel of every format, cubes and volumes, texts, fonts |
| `zero.unit.ucfb` | The container: chunks, nested levels, an animation's, broken files; hashes and tags |

### The basic engine test

`zero.engine` (`tests/engines/zero/engine.cpp`), without the game's
files: so far it only checks that an empty install isn't taken for a
game, against its record (`data/engine-record.txt`).

### The game-files test

`zero.gamedata.<step>` (`tests/engines/zero/gamedata.cmake`), with the
game's folder in `RELUVA_SWBF`, or added in the launcher:

```bash
RELUVA_SWBF=<install> RELUVA_SWBF_CDS=<folder of the CDs> ctest --test-dir build -L gamedata -R zero
```

| Step | What it checks |
|---|---|
| `release` | What the game is taken for |
| `files` | Every data file is the original's, and every chunk reads: 141 files, 890,423 chunks |
| `open` | Every texture, font, text, model, animation, sky and map opens; what they name that isn't there: 14 textures |
| `import` | The game imported from the CDs (`RELUVA_SWBF_CDS`: their images, or a folder each), every file compared with the install's |

The records are in `tests/engines/zero/data/gamedata/english-1.0/`.

### What the automated checks don't cover

Everything a player would see: there's nothing to play yet. And how the
data viewer's pictures look, which has to be judged by eye.

## A playthrough by hand

Not yet: there's nothing to play. The launcher's windows for importing the
game and checking its files haven't been tried by hand either.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 24 December 2026 | English 1.0 | Linux | Import from the three CD images: 193 files, all byte for byte the install's |
| 24 December 2026 | English 1.0 | Linux, on a virtual display (Xvfb, a software GPU) | The data viewer: every map, the fonts, English texts, and some of the textures, models and animations; `nab1` flown through |
