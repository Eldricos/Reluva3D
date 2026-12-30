# Battleship: Surface Thunder: archives (`.mgf`)

> **Status:** decoded · **Code:** `src/engines/surfacethunder/formats/mgf.cpp` · **Checked on:** the English 1.0 release's eleven archives, 1,182 files, every one read · **Confidence:** confirmed unless marked

## Overview

Every file the game reads but its program and Bink's DLL is in an MGF
archive: nine in the install (`Data.mgf`, `English.mgf`, `Fonts.MGF`,
`Maps.mgf`, `Objects.mgf`, `Pics.mgf`, `Sounds.mgf`, `Sprites.mgf`,
`ai.mgf`) and two on the CD (`RESOURCE\MOVIES.MGF`, `RESOURCE\MUSIC.MGF`)
([game-files.md](../systems/game-files.md)). An archive is a table of
named files and their data, stored as they are: nothing is compressed
or encrypted by the archive (some of the files are compressed in their
own ways).

The files have no folders. Four archives also hold the studio's build
script for them (`Data.mak`, `Pics.mak`, `Sprites.mak`, `Fonts.mak`);
`Data.mak` names the tools that made them: `Goliath.exe`, `Filer.exe`
and `sluggle.exe`.

| Archive | Files | What's in them |
|---|---|---|
| `Data.mgf` | 60 | `.ini` tuning (ships, weapons, power-ups, the 20 missions' `TDmsnNN-00.ini`), `.fem` menu screens (text, as INI sections), `supreme.sai`, the scripts' commands ([sai.md](sai.md)), `.txt` sound events |
| `English.mgf` | 32 | `.mgText` text: the interface, the credits, 30 missions' ([mgtext.md](mgtext.md)) |
| `Fonts.MGF` | 32 | `.mgFont` fonts (Impact, Tahoma, Century Gothic, at several sizes) ([mgfont.md](mgfont.md)) |
| `Maps.mgf` | 70 | `.gmb` maps ([gmb.md](gmb.md)), `.geo` grids ([geo.md](geo.md)), `.mgTile` terrain ([mgtile.md](mgtile.md)), `.m2d` terrain swatches ([mgp.md](mgp.md#the-m2d-files)) |
| `Objects.mgf` | 422 | `.npf` 3D models, made from 3ds Max's `.ASE` exports (each names its source) ([npf.md](npf.md)) |
| `Pics.mgf` | 8 | `.mgp` pictures, 640 × 480 and smaller ([mgp.md](mgp.md)) |
| `Sounds.mgf` | 84 | `.mgSnd` sounds ([mgsnd.md](mgsnd.md)) |
| `Sprites.mgf` | 75 | `.mgs` sprites ([mgs.md](mgs.md)) |
| `ai.mgf` | 381 | `.gle` scripts ([gle.md](gle.md)) and two `.slg`, their editor's saves ([slg.md](slg.md)) |
| `MOVIES.MGF` | 6 | Bink movies (`.bik`), revisions 'f' and 'i' ([bink.md](../../../common/video/bink.md)) |
| `MUSIC.MGF` | 12 | `.mgMusic` music ([mgsnd.md](mgsnd.md)) |

## Layout

All numbers little-endian; offsets from the archive's start.

### The header

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | `MGFs` |
| 0x04 | 2 | 1, in every archive: with 0x06, a version *(inferred)* |
| 0x06 | 2 | 1, in every archive |
| 0x08 | 4 | the archive's size, in bytes |
| 0x0c | 4 | how many files |
| 0x10 | 4 | where the table ends and the data starts: the header, entries and names, which the program reads as one |
| 0x14 | 4 | where the entries start: 0x18 |

### The entries

From 0x18, 16 bytes each, sorted by name, ignoring case:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | where its name is, from the archive's start |
| 4 | 4 | its size |
| 8 | 4 | when it was put in: seconds since 1970, UTC *(inferred)*: the times fall between 1998 and 31 August 2000, the readme's date |
| 12 | 4 | where its data is, from the archive's start |

### The names and the data

The names, NUL-terminated, follow the entries; the files' data follows
the names, each file's after the one before with nothing between. Both
are in the order the files were put in, which isn't the entries' order.
Two archives have 16 zero bytes after the entries (`English.mgf`,
`ai.mgf`), and some zero bytes after the names up to the data, which the
header's 0x10 points past; the others have none.

### How the program reads it

The program opens an archive at 0x451740 and reads its header at
0x451da0. It refuses one that doesn't start `MGFs` (0x451dc0) or
whose words at 0x04 and 0x06 aren't both 1, read as one 0x00010001
(0x451dca). It then reads the first 0x10 bytes' worth, header,
entries and names, as one block (0x451df5), and turns the entries'
offsets into pointers (0x451e13 to 0x451e36). It doesn't look at the
archive's size at 0x08.

## In Reluva

- `MgfArchive` (`src/engines/surfacethunder/formats/mgf.h`), an
  `Archive`: it reads the table when it's opened, and each file as it's
  read, looked up by name in any case. Like the game, it refuses an
  archive whose words at 0x04 and 0x06 aren't 1 and 1; it also checks
  the size at 0x08, which the game doesn't, to catch a copy cut short.
- `reluva-tool surfacethunder mgf-list <file.mgf> [name filter]` lists an
  archive's files, and `reluva-tool surfacethunder mgf-extract <file.mgf>
  <output dir> [name filter]` writes them to a folder.

## Sources and checks

- **Where the facts come from:** the eleven archives, side by side: the
  header's size against each archive's, the entries against where each
  name and file starts, the files' types by their first bytes and names;
  the program's header reader at 0x451da0.
- **How it was checked:** every file of the eleven read by `MgfArchive`,
  each entry's data ending where the next begins and the last at the
  archive's end; the unit tests (`surfacethunder.unit.mgf`) read and
  refuse made-up archives.

## Open questions

None open.
