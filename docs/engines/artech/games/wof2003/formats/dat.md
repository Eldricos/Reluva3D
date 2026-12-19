# Wheel of Fortune 2003: data archives (`.dat`)

> **Status:** decoded · **Code:** `src/engines/artech/formats/dat.cpp` · **Checked on:** the English release's three archives, every one of their 14,964 entries unpacked · **Confidence:** from the code unless marked

## Overview

The game's pictures, sprites, sounds and animation sequences are in
three archives in its `Data` folder:

| Archive | Size | Entries | What they are |
|---|---|---|---|
| `wheel.dat` | 105.9 MB | 6,817 | 92 BMP, 5,690 UAP, 95 Wave, 940 Chunky: the studio, the wheel, the board |
| `menus.dat` | 10.4 MB | 1,913 | 2 BMP, 1,394 UAP, 237 Wave, 280 Chunky: the menus |
| `Vanna.dat` | 77.0 MB | 6,234 | Wave only: Vanna's voice |

An entry has no name, only a number and a type. The program numbers
them on from one archive to the next: opening an archive adds its count
to a running total (0x439f33), so an entry is named in the program by a
number across all the archives it has open, in the order it opened
them. The Contestant Exam asks for 0x20746 (0x4034e5), and what Reluva
played then was `menus.dat`'s entry 1862, sample for sample: so
`menus.dat`'s entries are 0x20000 and up *(inferred)*. The other
archives' numbers are for the hosted game to show.

## Layout

### Header

Checked by the program's opener (0x439c5a–0x439d48):

| Offset | Size | Field |
|---|---|---|
| 0x00 | 7 | `"Artech"` and a NUL, compared whole (0x439c9e) |
| 0x07 | 1 | 0 in every archive |
| 0x08 | 2 | Version, major: 2 |
| 0x0a | 2 | Version, minor: 3. Only 2.3 is opened (0x439cda) |
| 0x0c | 2 | 1 in every archive |
| 0x0e | 2 | 0 in every archive |
| 0x10 | 4 | 0 in every archive |
| 0x14 | 4 | The number of entries |
| 0x18 | 4 | Kept beside the count; different in each archive (`0xdae35328` in `wheel.dat`), and not a CRC-32 or Adler-32 of the header or table *(seen, not traced)* |

### Table

From 0x1c, 16 bytes an entry, read by 0x439e15–0x439f7b:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | The entry's offset in the file |
| 4 | 4 | Its size unpacked |
| 8 | 4 | Its type (below) |
| 12 | 4 | Its size packed |

The entries' data follows the table with no gap, each starting where
the one before ends, the last ending at the file's end *(seen, not
traced)*.

### Entries

Each entry is a zlib stream (RFC 1950): the program carries zlib 1.0.4.
Every entry of the three archives is.

### Types

The program's names for them, `LE_DATA_*`, are a table at 0x485b40:

| Type | Name | In this game |
|---|---|---|
| 0 | Unknown | |
| 1 | BMP | 800 × 600 24-bit Windows bitmaps: the backgrounds |
| 2 | DopeTAB | |
| 3 | UAP | Sprites: [uap.md](uap.md) |
| 4 | Native | |
| 5 | GBMTexture | |
| 6 | GBMPicture | |
| 7 | GenericBitmap | |
| 8 | Wave | WAV files: PCM 16-bit mono at 22,050 Hz, but `Vanna.dat`'s GSM 6.10 (format 0x31, 65-byte blocks of 320 samples) |
| 9 | String | |
| 10 | UserCreated1 | |
| 11 | IndexTable | |
| 12 | Chunky | Sequences: [sequences.md](sequences.md) |
| 13 | TextureArray | |
| 14 | 3DModel | |
| 15 | 3DPose | |
| 16 | HMD | |
| 17 | MESHX | |
| 18 | JPEG | |

Only types 1, 3, 8 and 12 are in this game's archives; the rest are the
engine's, for its other games.

## In Reluva

`artech::DatArchive` reads an archive's table and unpacks its entries
from the file when asked for; `parseDatHeader` and `unpackDatEntry` do
the same on bytes. The data viewer lists the pictures and sounds of
every archive in `Data`, and plays the sounds, Vanna's GSM 6.10 among
them ([gsm610.md](../../../../../common/audio/gsm610.md)). `reluva-tool artech dat-list` prints an
archive's table; `reluva-tool artech dat-extract` writes its entries to
files, the sprites as PNGs.

## Sources and checks

- **Where the facts come from:** the program's archive opener and
  reader (0x439c5a–0x439f7b) and its type names (0x485b40); the
  archives themselves for the values seen.
- **How it was checked:** `reluva-tool artech dat-extract` on all three
  archives: every entry unpacks to its size, its Adler-32 matching;
  `artech.unit.formats` on archives built in the test. The numbering:
  `menus.dat`'s entry 1862 found in the sound of a run
  (`artech.gamedata.exam-intro`).

## Open questions

- The word at 0x18: what it is, and what the program does with it.
- How the program names `wheel.dat`'s and `Vanna.dat`'s entries, and
  so in what order it opens the archives.
