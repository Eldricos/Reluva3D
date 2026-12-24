# StarCraft: testing

## Automated checks

### Unit tests

`tests/engines/starcraft/unit/`, a file per topic, each a suite
`starcraft.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `starcraft.unit.detection` | An unknown release is said to be one, and a folder without the game's files isn't the game |
| `starcraft.unit.formats` | Each reader, on whole and damaged files; the order the archives are looked in; that the CD key's files are known; and Verify Game Files |

The archives themselves are `common.unit.mpq`'s.

### The basic engine test

`starcraft.engine` (`tests/engines/starcraft/engine.cpp`), without the
game's files: so far, that an empty folder isn't taken for the game,
against its record (`data/engine-record.txt`).

### The game-files test

Not yet.

### What the automated checks don't cover

That the 1.05 release is recognised: it needs the game's own files
(`reluva-tool detect <game folder>`).

## A playthrough by hand

To come when the game is played.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-24 | English 1.05 | Linux | Recognised by `reluva-tool detect` |
| 2026-12-24 | English 1.05, and a US CD | Linux | Verify Game Files passes; every named file of the three archives and every map read; a unit, the title screen, the jungle and The Hunters looked at |
