# The Crystal Key: what is where on the CDs and in an install

> **Status:** decoded · **Code:** `src/engines/ishell/detection.cpp` · **Checked on:** version 1.1, both CDs and an install of it · **Confidence:** confirmed unless marked

## Overview

The game's files are split between its two CDs and the folder it's
installed to. The program reads a file from its own folder or from the CD
in the drive, as each document says.

## Layout

By path, 1,081 files in all:

| Where | Files | What |
|---|---|---|
| CD 1 alone | 474 | films, panoramas' moves and sounds of the jungle, the first world, the gates and the platform; `Setup.exe` |
| CD 2 alone | 364 | the same of the city and the ship |
| CD 1 and the install | 152 | the menus, the inventory, the five scenes, the documents (`Content/MEDIADB.DBB` and its indexes), the save table |
| All three | 14 | |
| Both CDs | 9 | pictures and sounds shared by the places |
| The install alone | 67 | the program, `KERNEL.dll`, `Nutshell.dll`, `Plugins/`, `Scripts/` (the cursors among them) and the uninstaller |

### Names

The CDs have the files' names twice: cut to 8.3 in the ISO 9660 volume,
and whole in the Joliet one. The documents use the whole ones. Of 826
files that the documents and the move tables name, 799 are found; the
other 27 are the authors' leftovers *(inferred)*.

The two CDs spell one folder differently, `102_Jung` and `102_jung`.

### The same path, different files

Only `Content/Media/102_City/radioDial.mov` differs: CD 1 and the install
have one of 1,541,320 bytes, CD 2 one of 1,253,073. Both are 61 pictures
over 4.07 seconds.

### Telling the CDs apart

An empty file in the root, `disk1cd` or `disk2cd`. The documents look for
these when the game asks for the other CD.

### Files that aren't what their names say

- `Save.pct` and `Dialog2.pct` are Photoshop files.
- `chair.jpg` is a PICT.
- `PlateDrillAway.pct` and `PlateDrillOut.pct` hold no picture. No
  document names them.

## In Reluva

`src/engines/ishell/detection.cpp` merges what the player gives it into
one folder, by the whole names, the first found of each path: an
install's, then the CDs' in the order of their names. So `radioDial.mov`
is CD 1's when both are added at once. The files that only installs have
come out of `Setup.exe`
([setup-factory.md](../../../../../common/setup-factory.md)).

It leaves behind the installers, the uninstaller, the CDs' marks, and the
Macintosh's folder icons that came along (`Icon[013]`).

## Sources and checks

- **Where the facts come from:** both CDs' images and an install,
  compared file by file.
- **How it was checked:** both images imported: 1,069 files, each byte
  for byte the CDs' or the install's. `ishell.unit.import` does the same
  with files made in code, as folders and as images.
