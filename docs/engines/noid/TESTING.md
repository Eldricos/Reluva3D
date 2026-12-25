# Avoid the Noid: testing

## Automated checks

### Unit tests

`tests/engines/noid/unit/`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `noid.unit.detection` | Recognising a made-up install, and Verify Game Files naming what's missing or damaged |
| `noid.unit.packed` | Unpacking files and banks of each kind, and refusing damaged ones |
| `noid.unit.pictures` | Reading pictures, masks and sampled sounds, refusing damaged ones, and drawing |
| `noid.unit.program` | Reading the program's tables, and refusing ones that make no sense |
| `noid.unit.pages` | The data viewer's pages, by their keys, and the engine having a viewer |

The songs and the speaker are shared code, tested by
`common.unit.adlib_song` and `common.unit.pc_speaker`.

### The basic engine test

`noid.engine` (`tests/engines/noid/engine.cpp`), without the game's files: a
made-up install is found, checked, unpacked and started, against its record
(`data/engine-record.txt`).

### The game-files test

```sh
RELUVA_NOID=/path/to/noid ctest --test-dir build -R '^noid\.gamedata' --output-on-failure
```

| Step | What it checks |
|---|---|
| `release` | Recognising the release |
| `files` | Every file, and the size and CRC-32 of what each packed one holds |
| `contents` | Every picture, table, song, tune and sound read, with a checksum of each, and of each floor as drawn |

### What the automated checks don't cover

- How the launcher shows it, and the data viewer in its window.
- How the sounds sound.

There's no game to play yet.

## A playthrough by hand

- [ ] Add the game's folder: its name, version and details show, with an
      icon the launcher draws.
- [ ] Verify Game Files passes. With a file renamed, it names it.
- [ ] Start it: it says it can't be played yet.
- [ ] In `reluva-viewer`, every page: pictures, animations and floors look
      right, and songs, tunes, effects and laughs sound right.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | 1.1 | Linux | In code, on a copy: each of the 32 files deleted, cut short, and changed in four places. Verify Game Files named it every time |
| 2026-12-25 | 1.1 | Linux, on a virtual screen | In Reluva's window, by sent clicks: its name, icon and details; what Start says; Verify Game Files on a whole copy, and on one with a file missing and one damaged. Not checked: Add Game's own dialog, or by a person |
| 2026-12-25 | 1.1 | Linux, in code | Against DOSBox 0.74-3: all 12 screens' pictures, all 13 songs' register writes and all 13 tunes' notes. What was compared, and how closely, is on their pages ([pictures](formats/pictures.md#sources-and-checks), [songs](../../common/audio/adlib-song.md#sources-and-checks), [tunes](../../common/audio/pc-speaker.md#sources-and-checks)) |
| 2026-12-25 | 1.1 | Linux, on a virtual screen | `reluva-viewer`'s four pages, by sent keys: what they show. Not checked: the sounds by ear, or anything by a person |
