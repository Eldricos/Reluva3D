# StarCraft: what is where on the CD and in an install

> **Status:** partial · **Code:** `src/engines/starcraft/formats/game_files.cpp`, `src/engines/starcraft/starcraft.cpp` · **Checked on:** an English install patched to 1.05, and the image of a US CD dated 11 March 1999 · **Confidence:** confirmed unless marked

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
| `patch_rt.mpq` | 56 | all | first (priority 3000) |
| `StarDat.mpq` | 2,924 | 2,438 | second (2000) |
| the CD's `INSTALL.EXE` | 890 | 171 | third (1000) |

[An archive](../../../common/mpq.md) keeps only hashes of its files' names,
so the others are there but can't yet be asked for. The patch has five of
its files in German, Spanish, French, Italian and Portuguese too (languages
0x407, 0x40a, 0x40c, 0x410 and 0x416), and its list of names only in
Portuguese.

What only the CD has: the campaigns' and the tutorial's maps
(`campaign\...\staredit\scenario.chk`, 31), 24 Smacker movies (`smk\`,
341 MB), the music (`music\*.wav`, 19), and the Macintosh release's files.

All three are version 0 of the format, with sectors of 4,096 bytes. Sounds
are packed as sounds; the rest by PKWARE's method or not at all.

### What `StarDat.mpq` holds

The main kinds, of the files read, and the page for each:

| Files | Count | What |
|---|---|---|
| `.wav` | 943 | Sounds and speech |
| `.grp` | 642 | [Pictures of units, buildings and icons](grp.md) |
| `.smk` | 433 | Portraits, and the menus' moving pictures |
| `.pcx` | 138 | [Pictures and palettes](pcx.md) |
| `.bin` | 60 | Dialogs (`rez\`), and the scripts of animations and computer players (`scripts\`) |
| `.lo?` | 94 | Where one picture sits on another *(inferred)* |
| `.dat` | 11 | [Tables](dat.md): units, weapons, sprites, orders, upgrades and others |
| `.tbl` | 10 | [Texts](tbl.md) |
| `.trg` | 11 | Triggers |
| `.cv5`, `.vf4`, `.vr4`, `.vx4`, `.wpe` | 8 each | [Terrain](terrain.md), 8 sets |
| `.got` | 24 | Kinds of custom game (`Templates\`) *(inferred)* |
| `.fnt` | 8 | Fonts |

### The version on the CD

`StarDat.mpq` also has the programs as the installer copies them.
`StarCraft.exe` there is product version 1.00: 979,456 bytes, linked 27
March 1998, MD5 `a54bcc643ab82f29a859cf61c4e4178f`. An install without the
patch is that version *(inferred)*. It plays, with the programs taken from
the archive and an install's `StarDat.mpq`: a new player, a briefing, a
mission and its menus. The CD's `INSTALL.EXE` has both, as
`files\StarCraft.exe` and `files\StarDat.mpq` (61,009,744 bytes).

### The player's own data

The installer (its script is `SetupDat\inst.ins`, in `INSTALL.EXE`) writes
data made from the CD key into `StarDat.mpq`: `font\font.ccd`,
`font\font.clh` and `font\font.gid`, 72 bytes each. It
belongs to the player: it's never shown, logged, or put in a test or a
page. The archive's hash probably differs between installs for it
*(inferred)*, so detection only asks that the file is there.

The CD's `StarDat.mpq` has none of the three, and with it the game stops as
it starts: "Starcraft was unable to open a required file", naming
`font\font.gid`. *(confirmed)* So Reluva doesn't import from the CD
alone, and doesn't make the data itself:
[PLAN.md](../PLAN.md#decisions).

## In Reluva

- **Detection** reads the names, sizes and hashes of the first 5,000 bytes.
- **`GameFiles`** opens the archives, in the order the game looks in them,
  and finds the names of their files: from their own lists, the lists of
  files in `arr\`, and every text that looks like a file's name in the
  programs and in the files found so far.
- **Verify Game Files** reads every named file of the two installed
  archives, and every map.
- **`reluva-tool starcraft`** lists and extracts. It refuses to extract or
  show the player's own data.

Not read yet: dialogs, scripts, triggers, fonts and the `.lo?` files.

## Sources and checks

- **Where the facts come from:** the files themselves; the priorities are
  the numbers `StarCraft.exe` gives Storm as it opens each archive.
- **How it was checked:** every file whose name is known was read to its
  end, and every sound unpacked and read as the WAV file it is.

## Open questions

- The names of the files not yet read.
- The first 5,000 bytes of another install's `StarDat.mpq`: the same?
