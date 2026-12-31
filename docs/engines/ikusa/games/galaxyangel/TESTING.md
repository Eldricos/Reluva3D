# Galaxy Angel: testing

## Automated checks

### Unit tests

`tests/engines/ikusa/unit/`, a file per topic, each a suite
`ikusa.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `ikusa.unit.detection` | The engine is there, and takes an empty folder for no game |
| `ikusa.unit.import` | Four made-up CDs, as folders and as images: imported together and one at a time, which are still wanted, both sets of movies, another game's CD and damaged voices refused; missing content; damaged files named |

### The basic engine test

`ikusa.engine` (`tests/engines/ikusa/engine.cpp`), without the game's
files, against its record (`data/engine-record.txt`). So far it only
checks that an empty install isn't taken for a game.

### The game-files test

`tests/engines/ikusa/gamedata.cmake`, against its records in
`data/gamedata/japanese-1.00/`:

```sh
RELUVA_GALAXYANGEL=<the game's folder> RELUVA_GALAXYANGEL_CDS=<a folder of its CDs> \
    ctest --test-dir build -L gamedata -R ikusa
```

| Step | What it checks |
|---|---|
| `release` | The folder is recognised |
| `files` | Every file the game needs, whole, by its MD5 (`reluva-tool ikusa check`) |
| `import` | The game imported from its four CDs, folders or images, with each set of movies, and every file of both checked the same way. It needs 2 GB free in the build's folder |

### What the automated checks don't cover

- **The game:** nothing of it is run yet.
- **Copies of the CDs that aren't images.** The import from folders is
  checked with made-up CDs only.
- **Whether text is right.** Wrong Japanese is easy to miss for someone
  who can't read it. A checksum of a screen says that it changed, not that
  it's right.

## A playthrough by hand

Nothing to play yet.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | Japanese 1.00 | Linux | Imported from images of the four CDs, with each set of movies. The launcher's list, details, icon and Import Game window, by pictures of them, the smaller movies picked with the mouse |
