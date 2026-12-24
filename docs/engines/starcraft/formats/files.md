# StarCraft: what is where on the CD and in an install

> **Status:** partial · **Code:** `src/engines/starcraft/starcraft.cpp` · **Checked on:** an English install patched to 1.05, and the image of a US CD dated 11 March 1999 · **Confidence:** confirmed unless marked

## Overview

The game's data is in three archives of Blizzard's MPQ format: two in the
installed folder and one on the CD, inside its installer. The game needs
the CD to play.

## Layout

### The installed folder

| File | Bytes | What |
|---|---|---|
| `StarCraft.exe` | 1,042,432 | The game: file version 1.12, product version 1.05, linked 8 March 1999, not packed or encrypted |
| `storm.dll` | 221,184 | Storm: 275 functions, exported by number alone |
| `StarDat.mpq` | 65,560,153 | The main archive |
| `patch_rt.mpq` | 566,212 | The patch's archive |
| `Local.dll` | 52,224 | Text and dialogs |
| `Smackw32.dll` | 95,232 | RAD Game Tools' player of the movies |
| `standard.snp`, `battle.snp` | 98,794 and 282,878 | Providers: IPX, modem and serial cable; Battle.net |
| `maps/` | 69 files | Maps (`.scm`): 39 at the top, and `campaign` (5, Enslavers), `ladder`, `oldladder` and `scenario` |
| `StarEdit.exe`, `StarEdit.hlp`, `EditLocal.dll`, `SEdit???.loc`, `Riched20.dll` | | The map editor |
| `bnupdate.exe` | 167,936 | Battle.net's updater |
| `Readme.hlp`, `patch.txt`, `License.txt` | | Documents |

### The CD

One data track, with no CD audio, labelled `STARCRAFT`. `INSTALL.EXE`,
606,857,006 bytes, is a program with an archive from byte 0x42000. The
rest is not needed to play: the autorun program, help pages, DirectX 5
and an Internet provider's software.

### The archives

| Archive | Files | Read, with their names | Looked in |
|---|---|---|---|
| `patch_rt.mpq` | 56 | 31 | first (priority 3000) |
| `StarDat.mpq` | 2,931 | 2,351 | second (2000) |
| the CD's `INSTALL.EXE` | 892 | 164 | third (1000) |

An archive keeps only hashes of its files' names, so the others are there
but can't yet be asked for. Some may be one file in several languages: the
patch's come neutral and in German, Spanish, French, Italian and
Portuguese (languages 0x407, 0x40a, 0x40c, 0x410 and 0x416).

What only the CD has: the campaigns' and the tutorial's maps
(`campaign\...\staredit\scenario.chk`, 31), 24 Smacker movies (`smk\`,
341 MB), the music (`music\*.wav`, 19), and the Macintosh release's files.

All three are version 0 of the format, with sectors of 4,096 bytes.
Files are encrypted or not, and compressed by PKWARE's method, or, for
sounds, by ADPCM with or without Huffman coding.

### What `StarDat.mpq` holds

The main kinds, of the files read:

| Files | Count | What |
|---|---|---|
| `.wav` | 943 | Sounds and speech |
| `.grp` | 642 | Pictures of units, buildings and icons |
| `.smk` | 410 | Portraits, and the menus' moving pictures |
| `.pcx` | 97 | Pictures and palettes |
| `.bin` | 60 | Dialogs (`rez\`), and the scripts of animations and computer players (`scripts\`) |
| `.lo?` | 94 | Where one picture sits on another *(inferred)* |
| `.dat` | 11 | Tables: units, weapons, sprites, orders, upgrades and others |
| `.tbl` | 10 | Text |
| `.trg` | 11 | Triggers |
| `.cv5`, `.vf4`, `.vr4`, `.vx4`, `.wpe` | 8 each | Terrain, a set for each of 8 tilesets |
| `.fnt` | 8 | Fonts |

### The version on the CD

`StarDat.mpq` also has the programs as the installer copies them.
`StarCraft.exe` there is product version 1.00: 979,456 bytes, linked 27
March 1998, MD5 `a54bcc643ab82f29a859cf61c4e4178f`. An install without the
patch is that version *(inferred)*, which hasn't been tried.

### The player's own data

The installer writes data made from the CD key into `StarDat.mpq`:
`font\font.ccd`, `font\font.clh` and `font\font.gid`, 72 bytes each. It
belongs to the player: it's never shown, logged, or put in a test or a
page. The archive's hash probably differs between installs for it
*(inferred)*, so detection only asks that the file is there.

## In Reluva

Detection reads the names, sizes and hashes of the first 5,000 bytes. The
archives aren't read yet.

## Sources and checks

- **Where the facts come from:** the files themselves; the priorities are
  the numbers `StarCraft.exe` gives Storm as it opens each archive.
- The layout of the archives is as described in Justin Olbrantz's
  "The MoPaQ File Format", checked against these three.
- **How it was checked:** every file whose name is known was read to its
  end by a throwaway reader, without one bad sector. Sounds' sectors were
  found but not decoded.

## Open questions

- The names of the files not yet read.
- The first 5,000 bytes of another install's `StarDat.mpq`: the same?
