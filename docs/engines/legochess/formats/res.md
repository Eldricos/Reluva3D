# LEGO Chess: the archives (`.res`)

> **Status:** decoded · **Code:** `src/engines/legochess/formats/res_archive.cpp` · **Checked on:** the English release, all 3 archives (December 2026) · **Confidence:** confirmed

## Overview

`pirates.res`, `western.res` and `tutorial.res`, beside the program, hold
most of its files: the models, their textures and animations, the captures
and the tutorial's speech. The program asks for each by a path,
`western/kingvqueen/cut.cam`, and looks for it in the archives and on the
disk alike. The files are stored as they are, neither packed nor
encrypted. All numbers are little-endian, here and in the other formats.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | where the directory starts |
| 4 | | the files' data, end to end, up to the directory |

The directory goes on to the end of the file. It's a tree of entries, the
first being the root's first; offsets of entries are from the directory's
start, `0xffffffff` for none.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | a folder's first entry |
| 4 | 4 | the next entry in the same folder |
| 8 | 4 | 1 for a folder, 0 for a file |
| 12 | 4 | the file's size |
| 16 | 4 | where its data is, from the archive's start |
| 20 | | its name, ended by a zero byte |

Files with the same bytes share them.

## Behaviour

The program finds a file by walking the tree, in any case (0x4542f0). It
keeps a folder it's in (0x4542c0), from which a name without a path is
looked for (0x454450).

## In Reluva

`ResArchive` reads an archive, and `GameData` puts the three together
with the loose files, all by the program's paths. The viewer's pages take
their files from it.

- `reluva-tool legochess archive <file.res>` lists an archive, and with a
  folder after it writes the files there.
- `reluva-tool legochess check <game folder>` reads every file of the game,
  loose or in the archives, and names those it can't.

The host doesn't use the reader: the program reads the archives itself.

## Sources and checks

- **Where the facts come from:** the three archives themselves; then the
  program's own search, at the addresses above. The published script for
  these archives isn't used ([PLAN.md](../PLAN.md#decisions)).
- **How it was checked:** every byte of the three files accounted for, the
  data meeting end to end with no gap and no overlap;
  `legochess.unit.game_data`, on archives built in the test, damaged ones
  too; and the `data` step of the test with the game's files.
