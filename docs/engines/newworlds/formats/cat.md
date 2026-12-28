# Star Trek: New Worlds: archives (`.cat`)

> **Status:** decoded · **Code:** `src/engines/newworlds/formats/cat_archive.cpp` · **Checked on:** the 24 archives of the English retail release · **Confidence:** confirmed unless marked

## Overview

Every file the game reads but `level.dat`, `game.ini` and `Media/` is kept
in one of the install's 24 `.cat` archives: each side's (`fed`, `kli`,
`rom`) `actor`, `build`, `gui` and `misc`; the native races' (`for`)
`actor`, `build` and `misc`; one per planet type (`alnwrld`, `alpwrld`,
`deswrld`, `icewrld`, `redwrld`, `vlcwrld`); and the shared `glblgame`,
`glblgui` and `misc` ([README.md](../README.md#what-the-game-is-made-of)).
An archive is a tree of chunks: a table of contents, then the stored files
and the folders holding them. STNW.exe refers to what's in them only by a
resource id, which each table entry carries.

## Layout

All values are little-endian.

### Chunks

The whole file is a tree of chunks. Every chunk is:

| Offset | Type | Meaning |
|---|---|---|
| 0 | u16 | tag |
| 2 | u32 | payload size (excluding these 6 bytes) |
| 6 | … | payload |

Tags seen in the 24 retail archives:

| Tag | Kind | Stored extensions | Notes |
|---|---|---|---|
| `0x00` | container | | purpose unknown; in `*actor`, `formisc`, `glblgame`, `misc` |
| `0x01` | root | | the whole file; size = file size − 6 |
| `0x05` | table of contents | | see [Table entries](#table-entries) |
| `0x11` | file | `.gmf` | only in the planet (`*wrld`) archives ([gmf.md](gmf.md)) |
| `0x16` | file | `.lbp`, `.mp0`–`.mp4`, `.eb0`, `.eb1`, `.fbp` | textures ([lbp.md](lbp.md)); also one `.stb` in `misc.cat` |
| `0x17` | file | `.geo` | models ([geo.md](geo.md)) |
| `0x25` | file | `.arf` | animation frames, only in the `*actor` archives ([arf.md](arf.md)) |
| `0x26` | file | `.fif` | a font's glyph table ([fif.md](fif.md)), inside `0x27` |
| `0x27` | container | | inside `0x28`: a font's `.fif` and its `.fbp` image |
| `0x28` | container | | one font, in the `*gui` archives |
| `0x29` | container | | a texture set: an `.mmb` followed by its levels ([lbp.md](lbp.md#texture-sets)) |
| `0x2a` | file | `.mmb` | 8 bytes in the cases seen; first item of a `0x29` set |
| `0x2c` | file | `.mdl` | model descriptions, 522 in `misc.cat` ([mdl.md](mdl.md)) |
| `0x32` | file | `.stb` | string tables ([stb.md](stb.md)) |
| `0x33` | file | `.wav` | sounds ([wav.md](wav.md)) |

Which tags are containers isn't stored anywhere, so a reader needs this
list.

### The file

```text
0x00  chunk tag 1 (root), size = file size - 6
0x06    chunk tag 5 (table of contents), size T
0x0c      u32 entry count
0x10      entries, one after another (file 334 bytes, container 264 bytes)
0x0c+T  item chunks, in entry order; folders contain their children's chunks
```

`rommisc.cat` has 29 files and 2 folders: 29 × 334 + 2 × 264 + 4 = 10218 =
T. For `glblgame.cat`, T = 107372 with 342 entries works out to exactly 244
files and 98 folders.

### Table entries

| Entry offset | Type | Meaning |
|---|---|---|
| +0x000 | u32 | offset: the item's chunk is at file position offset + T (positions in the file as if the table's contents were removed: the first is 12, right after the two chunk headers) |
| +0x004 | u32 | the resource id ([Resource ids](#resource-ids)): its low bytes count up by 1 an entry, each folder taking one extra after its last child (in `rommisc.cat`, folder 18 holds 19 and 20, and the next entry is 22); its top byte is the archive's number (`0x15` in every entry of `rommisc.cat`, `0x17` in `glblgame.cat`) |

Container entries end there plus 256 bytes (264 in all). File entries go
on:

| Entry offset | Type | Meaning |
|---|---|---|
| +0x008 | char[260] | the build machine's path, NUL-terminated (260 is Windows' `MAX_PATH`); the bytes after the NUL are leftover memory of the packing tool |
| +0x110 | u16 | mode, e.g. `0x8124`, a regular read-only file (a C `stat` copy) *(inferred)* |
| +0x112 | u16 | link count (1) |
| +0x11e | u32 | the source file's size. It differs from the chunk's payload for the `.gmf` and `.geo` files (in `rommisc.cat`, 6 of 29, its 6 `.geo` files), which were presumably converted as they were packed *(inferred)*; the chunk's size is the one to use |
| +0x122 | u32 | access time (Unix time, the date only, as FAT keeps it) |
| +0x126 | u32 | modification time (Unix time) |
| +0x12a | u32 | creation time (Unix time) |
| +0x12e | u32 | modification time again |
| +0x132 | u32 | Windows file attributes (`0x20` archive, `0x21` archive and read-only) |
| +0x142 | 12 bytes | unknown; the values look random, probably more leftover memory *(guessed)* |

Example (`rommisc.cat` entry 0): offset 12, so the chunk at 10230, tag
`0x32`, size 3168, modified 2000-08-14 23:14 UTC, path
`c:\prjs\game\stc\bin\rsc\dat\pc_win32\str\eng\miss\rom01.stb`.

### Resource ids

Bytes 4–7 of every .cat table entry hold the id the executable uses for
that resource. Containers have ids too. The top byte is the archive's
number and the low bytes a sequence number within it:

| # | Archive | # | Archive | # | Archive | # | Archive |
|---|---|---|---|---|---|---|---|
| 0 | misc | 6 | vlcwrld | 12 | kliactor | 18 | forbuild |
| 1 | glblgui | 7 | deswrld | 13 | romactor | 19 | fedmisc |
| 2 | fedgui | 8 | alnwrld | 14 | foractor | 20 | klimisc |
| 3 | kligui | 9 | redwrld | 15 | fedbuild | 21 | rommisc |
| 4 | romgui | 10 | alpwrld | 16 | klibuild | 22 | formisc |
| 5 | icewrld | 11 | fedactor | 17 | rombuild | 23 | glblgame |

`CatEntry::id` holds this id and `CatArchive::findById` looks entries up by
it. `reluva-tool newworlds cat-list` prints it.

## In Reluva

`CatArchive` (`src/engines/newworlds/formats/cat_archive.cpp`) reads the
table by these rules, checks that every chunk lies inside the file, and
finds an entry by its name or, as the executable does, by its id
(`CatArchive::findById`). The engine opens all 24 at the start
(`openArchives`), and the launcher's Verify Game Files opens each as far as
its table (`src/engines/newworlds/newworlds.cpp`). The data viewer's pages
show what the archives hold, each page one kind of file. Commands:

- `reluva-tool newworlds cat-list <file.cat>` lists an archive, with each
  entry's id;
- `reluva-tool newworlds cat-extract <file.cat> <output dir> [name filter]`
  writes its files out;
- `reluva-tool newworlds cat-probe <file.cat>` checks an archive against
  this page, and works out the kind of any tag not in the list.

## Sources and checks

- **Where the facts come from:** hex dumps of `rommisc.cat` and
  `glblgame.cat` (October 2026), then every archive of the retail install;
  the resource ids from STNW.exe, which looks resources up by them (its
  list of archives at file offset 0x23be4c gives each its number).
- **How it was checked:** `cat-probe` walks each table by these rules
  alone, checking that every chunk starts where the one before ended, that
  the walk ends exactly at the table's end and that the last chunk ends at
  the file's end: all 24 archives pass. The portraits' ids in the
  executable's tables are found in the GUI archives
  (`reluva-tool newworlds exe-check`).

## Open questions

- What the `0x00` containers are for.
