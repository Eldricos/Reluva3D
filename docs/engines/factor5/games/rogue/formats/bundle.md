# Rogue Squadron 3D: the front end's bundles (`BUNDLE.000` to `.002`)

> **Status:** decoded · **Code:** `src/engines/factor5/formats/bundle.cpp` · **Checked on:** English 1.3, all 5 files · **Confidence:** confirmed on the files unless marked

## Overview

Uncompressed archives of the front end's files. The install and the CD
have one each of two of them, and the index of the other's:

| File | Files listed | Holds them |
|---|---|---|
| `BUNDLE.000` | 42 | Yes: 21 sounds, 9 fonts, 8 movies, 2 GIFs, the start script, a cursor |
| `BUNDLE.001` | 124 | No: the index of the CD's `ROGUE/DATA/BUNDLE.001` |
| `BUNDLE.002` | 10 | Yes: screens' layouts, `*_P.SLB` *(inferred)* |
| `ROGUE/DATA/BUNDLE.000`, on the CD | 42 | No: the index of the install's `BUNDLE.000` |
| `ROGUE/DATA/BUNDLE.001`, on the CD | 124 | Yes: 106 pictures, 13 screens' layouts and 5 scripts *(inferred)* |

`BUNDLE.003` isn't one: it holds the
[force feedback effects](force-effects.md).

## Layout

Chunks: a 4-letter name and a **big-endian** size, which leaves out those
8 bytes. Every other number is little-endian.

### Chunks

| Chunk | What it holds |
|---|---|
| `BUND` | The whole file: the two below |
| `BNHD` | The index |
| `BNDT` | The files, one after another with nothing between; not there in a bundle that only lists |

### `BNHD`

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | 12 in all |
| 4 | 4 | `0x80000000` in all |
| 8 | 2 | 0 in all |
| 10 | 2 | How many files |
| 12 | 2 | 0 in all |
| 14 | 1 | `0xAA` in all: the key the names are hidden with *(inferred)* |
| 15 | 19 | 0 in all |
| 34 | 65,536 | 32,768 slots of 2 bytes, a hash table of the names *(inferred)*: an entry's number, or the number of files for an empty slot. Each entry is in one slot |
| 65,570 | 252 each | The entries |

### Entry (252 bytes)

| Offset | Size | Field |
|---|---|---|
| 0 | 200 | The name, a whole path ending in a zero, each byte XORed with the key. What follows the zero is left over |
| 200 | 4 | The file's size |
| 204 | 4 | Where it is, from the start of `BNDT`'s data |
| 208 | 44 | 0 in all |

## In Reluva

`factor5::BundleArchive`, which finds a file by its name in the entries, not
by the table. `factor5::GameFiles` opens the bundles that hold files with
the [game's data](data-dat.md). What they hold: [.BM](bm.md),
[.SAD](snd.md#sad), [.SNM](../../../../../common/video/sanm.md), and
[what isn't read](other-files.md).

## Sources and checks

- **Where the facts come from:** the bytes of the five files.
- **How it was checked:** `reluva-tool factor5 formats` reads every file;
  `factor5.unit.archives` reads a bundle built in the test. The sizes
  add up to `BNDT`'s in the three that have it, every entry is in the
  table once, and each pair's indexes agree on every name, size and place.

## Open questions

- How a name gives its slot in the table.
