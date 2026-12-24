# Star Trek: Starfleet Academy: the archives (`data.dat`, `music.dat`)

> **Status:** decoded · **Code:** `src/engines/stacademy/formats/dat.h` · **Checked on:** English 1.00, both archives, 6,703 files · **Confidence:** confirmed unless marked

## Overview

Everything the installed game reads but its films and voices, which are
loose on the CDs. The program looks for a loose file first
*(inferred)*. It's the first kind of Interplay's archive, as Fallout has.

## Layout

Big-endian. Names use `\` between folders, and are found in any case.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | How many folders |
| 4 | 12 | Not used here |
| 16 | | Each folder's name: a byte of length, then the letters. `.` is the top |
| | | For each folder in turn, its files (below) |

A folder's files start with their number (u32) and 12 bytes not used here.
Each is:

| Size | Field |
|---|---|
| 1, then that many | Its name |
| 4 | Attributes: 0x40 if packed, else 0x20 |
| 4 | Where it is in the archive |
| 4 | Its size |
| 4 | Its packed size, 0 if it isn't packed |

### Packed files

Blocks, each a word and its data. The word's low 15 bits are the data's
length; its top bit says that the data is as it was. 0 ends the file. Other
blocks are LZSS: a byte of flags, lowest bit first, for the eight things
after it. A 1 is a byte as it is. A 0 is two bytes that copy from a window of 4,096:
the place is the first byte and the second's high half above it, the length
the second's low half and 3. Each block starts with a window of spaces,
written from 4,078 on.

## In Reluva

`DatArchive`, an `Archive`, reads a file when asked for it. `GameFiles`
(`src/engines/stacademy/game/game_files.h`) has both archives and the loose
files. `reluva-tool stacademy list` and `extract` use it.

## Sources and checks

- **Where the facts come from:** the published
  [description](https://formats.kaitai.io/fallout_dat) of Fallout's, and
  the files.
- **How it was checked:** every file unpacks to exactly its size
  (`stacademy.gamedata.files`), and `stacademy.unit.formats`. The word's top
  bit shows in 16 files that end in a short block kept as it was.
