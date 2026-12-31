# Rogue Squadron 3D: the game's data (`DATA.HDR`, `DATA.DAT`)

> **Status:** decoded · **Code:** `src/engines/factor5/formats/data_archive.cpp` · **Checked on:** English 1.3, its one pair of files · **Confidence:** confirmed on the files unless marked

## Overview

An uncompressed archive of everything outside the front end, in
`DATA/OUT/`. `DATA.HDR` lists the sections of `DATA.DAT`, and each section
has a directory of its own.

| Section | Entries | What it is |
|---|---|---|
| `data` | 891 | The game's files, in folders |
| `dbg_data` | 1 | A font, `dbg_font`: left from debugging *(inferred)* |
| `data2` | 4 | Two more models with their materials, `koelsch` and `c_kolsch` |

## Layout

All numbers little-endian.

### `DATA.HDR` (32 bytes for each section)

| Offset | Size | Field |
|---|---|---|
| 0 | 16 | The section's name, padded with zeros |
| 16 | 12 | 0 in all three |
| 28 | 4 | Where the section starts in `DATA.DAT` |

### A section

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Where its directory is, from the section's start |
| 4 | 4 | The directory's size: 32 bytes for each entry |
| 8 | 8 | 0 in all three |
| 16 | | The files, each starting on a multiple of 16 |

The directory is last: the next section starts where it ends.

### Directory entry (32 bytes)

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Where the file is, from the section's start; for a folder, its first file |
| 4 | 4 | The file's size; for a folder, its files' together, rounded up |
| 8 | 4 | -1 in all |
| 12 | 1 | Bit 7: a folder. Bit 1 is set in some files and folders, meaning unknown |
| 13 | 1 | 0 in all |
| 14 | 2 | For a folder, 32 times the number of entries in it, itself and those of its own folders included; 0 for a file |
| 16 | 16 | The name, padded with zeros |

A folder's entries follow it at once.

### What `data` holds

The kinds, by the end of their names, each with its page.

| Name ends | Files | Bytes | What it is |
|---|---|---|---|
| `_HOB` | 184 | 1,778,208 | [Models](hob.md), one or more to a file |
| `_HMT` | 184 | 4,450,548 | Each model's [materials and textures](hmt.md) |
| `_hmp` | 20 | 2,135,884 | Each level's [landscape](landscape.md): its heights |
| `_TEXT`, `_TEX` | 20 each | 3,374,560 and 8,500 | Each level's [textures](landscape.md#textures-_text), and a list |
| `dat` | 23 | 1,273,888 | Each level's [objects](dat.md) |
| `_gvm` | 20 | 58,856 | Each mission's [script](gvm.md), compiled |
| `_SNG` | 97 | 632,316 | [Songs](sng.md) |
| `_SND` | 4 | 9,873,274 | The [sound library's](snd.md) project, pool, directory and samples |
| `speech` | 1 | 3,265,508 | [Speech](speech.md) |
| In `backdrop/` | 61 | 608,688 | JPEG pictures; 33 more are [the game's own](picture.md) |
| `_TXT` | 3 | 224,962 | The game's [text](txt.md) |
| `_DEM` | 6 | 43,200 | [Recorded flights](dem.md) |
| `_intro`, `_extro` | 16 each | 553,112 and 391,184 | The missions' opening and closing scenes; [not read](other-files.md) |

The rest are [sprites](sprites.md), fonts ([picture.md](picture.md)),
the walkers' [motions](motion.md), four palettes (`_PAL`: red, green, blue
and alpha for each colour) and [settings](other-files.md).

## In Reluva

`factor5::DataArchive`; a file's name starts with its section's
(`data/level/lv_0/hmp`). `factor5::GameFiles` opens it with the
[bundles](bundle.md) and tells each file's kind from its name.
`reluva-tool factor5 formats` reads every one, and `extract` copies one
out.

## Sources and checks

- **Where the facts come from:** the bytes of the two files.
- **How it was checked:** the three directories read to their ends;
  `factor5.unit.archives` reads an archive built in the test. Every file is inside its section and overlaps no other,
  every folder's count ends inside its parent's, and the sections fill
  `DATA.DAT` exactly.

## Open questions

- Bit 1 of the byte at 12.
- The 3,238 bytes between `samp_SND` and `speech` that no entry names.
