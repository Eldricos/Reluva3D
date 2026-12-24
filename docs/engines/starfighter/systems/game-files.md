# Star Wars: Starfighter: the game's files

> **Status:** done · **Code:** `src/engines/starfighter/detection.cpp`, `src/engines/starfighter/release_files.cpp` · **Checked against:** an image of the English (US) 1.0 CD and an install of it · **Confidence:** confirmed unless marked

## Overview

What the CD holds, what its setup installs, how a release is told apart,
and how Reluva imports the game.

## How it works

### The CD

| On the CD | What it is |
|---|---|
| `GAMEDATA/DATA1.HDR`, `DATA1.CAB`, `DATA2.CAB` | The game, in an InstallShield 6 cabinet ([installshield.md](../../../common/installshield.md)) |
| `GAMEDATA/GAME/EUROPA.EXE` | The game's program, loose |
| The rest of `GAMEDATA/`, `INSTALL/`, DirectX's folders | Setup's own files, and DirectX 8 |

The cabinet's groups:

| Group | Files | What they are |
|---|---|---|
| `Game Files` | 77 | The libraries, `common.pak`, `resource.pak`, music |
| `Launcher Files` | 36 | `Starfighter.exe`, and what it uses, in `Install/` |
| `English Files` | 3,528 | `english.pak`, the documents, cut scene sound, movies, speech |
| `Game Exe` | 1 | `Game/Europa.exe` |
| Names in angle brackets (`<Support>...`) | | Setup's own, not installed with the game |

The first four, 3,642 files, are the install's, under the same names.
`Game/Europa.exe` is only listed in the cabinet, with its size and MD5: its
offset is 0, and its data is the loose file, at the same path from the
header's folder.

### Telling releases apart

One release is known, English (US) 1.0, its version from its readme.

| File | Size | MD5 of the whole file |
|---|---|---|
| `Game/Europa.exe` | 1,376,256 | `29ee434af169cfce1026a765c8f30a4b` |
| `Game/resource.pak` | 200,583,559 | `f3164a2c86926c6e9a1a9d454e12b18e` |
| `Game/common.pak` | 172,070 | `0a51bbcd5a6bd67c9d782193033a6813` |
| `Game/english.pak` | 335,751 | `c485d473d09f2f06e579f7338030054b` |

## In Reluva

- **Recognising it:** by `Europa.exe`, `english.pak` and `resource.pak`
  (their sizes, and the MD5 of their first 5,000 bytes); any other release
  by its program, libraries and packfiles' names, as an unknown release.
- **Importing it:** the files of every group but setup's own, from the CD,
  a copy or an image, each checked by the cabinet's MD5 as it's unpacked. The
  release is told by the MD5s in the header. Without a volume or the loose
  program the import is incomplete, and says how many files are missing. An
  install is copied as it is; a CD in the same folder comes first.
- **Verify Game Files:** of the known release, every file in `Game/` but the
  speech by its size and MD5, and that all 3,471 speech files are there. Of
  another, that the files it's recognised by are there and its packfiles'
  directories are whole.
- **Commands:** `reluva-tool import`, `reluva-tool starfighter verify`.

## Sources and checks

- **Where the facts come from:** the CD's image and its cabinet's header,
  against the listing of an install.
- **How it was checked:** an import from the CD's image gave the install's
  3,642 names, and every file matches the cabinet's size and MD5. The 263
  of them at hand from the retail install are byte for byte the same; its
  other files, all speech, were compared by name only.
  `starfighter.gamedata.import` repeats the import.
