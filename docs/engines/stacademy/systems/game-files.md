# Star Trek: Starfleet Academy: the game's files

> **Status:** done · **Code:** `src/engines/stacademy/detection.cpp` · **Checked against:** images of the five CDs of the English 1.00 release and an install made from them · **Confidence:** confirmed unless marked

## Overview

Where the game's files are, on its five CDs and once installed, how a
release and a CD are told apart, and what an import makes of them.

## How it works

### The install

The installer copies files from CD 1 as they are, some under other names,
by the list in its `FILELIST.TXT`. The install is the same as the CD's
files byte for byte.

| Installed | On CD 1 | What |
|---|---|---|
| `sfa.exe` | `SETUP\SFAVC.___` | The program, drawing in software |
| `sfad3d.exe` | `SETUP\SFAD3D.___` | The program, drawing with Direct3D |
| `data.dat`, `music.dat` | `SETUP\` | Its archives |
| `movies\grs\` | `MOVIES\GRS\` | 56 files: short films and their subtitles |
| `readme.txt`, `netproft.txt` | the root | The readme, and a guide to Net Profit, a network game |
| `ereg\` | `EREG\` | Interplay's electronic registration |
| `sfa.cfg` | made by `CONFIG.EXE` *(inferred)* | `moviePath=` and `voicePath=`, the CD's drive |
| `savegame\`, `data\` | made empty | |

### The CDs

Each has `MOVIES` and `SOUNDS`, with a folder in them for each part of the
story: `G<nn>` between missions, `M<nn>` a mission's. No folder is on two
CDs. The game asks for a CD when it needs a film from it, by the list in
`CDLIST.LST` (the message at `0x43d8ed`), and knows it by its volume label,
`SFACD_1` to `SFACD_5` (`0x43d690`).

| CD | Between missions | Missions |
|---|---|---|
| 1 | `G00` to `G05`, `GRS` | `M01`, `M02`, `M12`, `M13` |
| 2 | `G06` to `G11` | `M05`, `M06`, `M07`, `M09` |
| 3 | `G12` to `G18` | `M08`, `M14` to `M17` |
| 4 | `G19` to `G24`, `G30` | `M18` to `M23` |
| 5 | `G25` to `G29`, `G31`, `G32` | `M26`, `M28`, `M29` |

On CD 1, `MOVIES\M02\M02MCZ01.SVE` is empty, and its directory entry
points past the end of the disc
([CD images](../../../common/cd-images.md)).

## In Reluva

- **Detection** knows the English 1.00 release by the start and size of
  `sfa.exe`, `sfad3d.exe`, `data.dat` and `music.dat`. Any other with
  `sfa.exe`, `data.dat` and `music.dat`, a patched one among them, is found by
  name, as "(unknown release)".
- **Import Game...** takes a CD, a copy of one, its image, an install, or
  a folder holding several of these; *Add Another CD...* adds the rest.
  A copy of a CD has no label, so it's known by its folders, all of which
  have to be there. CDs copied over one another into one folder are each
  found. Nothing is imported until all five are there.
- **What an import holds:** the install's files, without the registration
  and `sfa.cfg`, and each CD's `MOVIES` and `SOUNDS` under `cd1/` to
  `cd5/`. It comes to 2.6 GB. The short films are there twice, 105 MB, as
  they are for a player with CD 1 in the drive.
- **Saved games** in an install (`savegame\`) aren't copied yet.
- **Discs Needed:** a folder without all five CDs' files, as an install is,
  isn't added as it is.
- **Verify Game Files** checks the known release's programs and archives,
  that each folder of films and voices has as many files and bytes as the
  CD's, and that every `.MVE` starts as one. Of another release it checks
  that each is there.

`reluva-tool stacademy verify <game folder>` does the last two.

## Sources and checks

- **Where the facts come from:** the discs' and the install's files; the
  installer's `SETUP.INI` and `FILELIST.TXT`; `sfa.exe` at the addresses
  given.
- **How it was checked:** the five images were imported, and every file
  compared with the image's; the installed ones were compared with the
  install. `stacademy.unit.detection` and `stacademy.unit.import` check
  the same on made-up CDs.

## Open questions

- Whether other releases, digital ones among them, lay their files out
  as Reluva looks for them: see [UNCONFIRMED.md](../UNCONFIRMED.md).
