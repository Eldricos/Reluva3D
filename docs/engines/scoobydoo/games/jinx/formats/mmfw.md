# Scooby-Doo! Jinx at the Sphinx: MMFW resource files

> **Status:** decoded · **Code:** `src/engines/scoobydoo/formats/mmfw.cpp` · **Checked on:** the GSP CD's nine resource files, each read to its end and its checksum matched (December 2026) · **Confidence:** from the code unless marked

## Overview

The game keeps its pictures, sounds, films and scripts in MMFW resource
files, four kinds with one layout: a header, a table of where each entry
starts, a table of each kind's own, then the entries' data. This page is
the part they share; each kind has a page of its own for its table and
entries.

| Kind | Tag | Files | Entries | Page |
|---|---|---|---|---|
| Pictures | `MMFW Pictures` | `HD.MMP`, `Mummy.MMP` | 1,613 and 2,091 | [mmp.md](mmp.md) |
| Sounds | `MMFW Sounds` | `HD.MMA`, `Mummy.MMA` | 507 and 1,305 | [mma.md](mma.md) |
| Films | `MMFW Films` | `Mummy_HD.MMF`, `Mummy.MMF`, `Mummy_01.MMF`, `Mummy_02.MMF` | 4, 10, 19 and 43 | [mmf.md](mmf.md) |
| Scripts | `MMFW Scripts` | `Mummy.mms` | 1,666 | [mms.md](mms.md) |

The `HD` files are on the hard disk, the rest on the CD
([systems/game-files.md](../systems/game-files.md)). The framework came
from the Macintosh: the files are big-endian but for the scripts, their
times count from 1904, and their points and rectangles put the vertical
before the horizontal, as QuickDraw's do.

## Layout

The numbers are in the byte order the header gives: big-endian (`MM`) in
pictures, sounds and films, little-endian (`II`) in scripts.

### The header

Read at `0x418120`, for every kind.

| Offset | Size | Field |
|---|---|---|
| `0x00` | 16 | The kind's tag, padded with zeros: the program compares it with the one it expects |
| `0x10` | 2 | The byte order: `MM` or `II` (read at `0x428e80`) |
| `0x12` | 2 | Version: 3, or the program refuses the file |
| `0x14` | 4 | Checksum of the file from `0x18` to its end ([The checksum](#the-checksum)) |
| `0x18` | 2 | The file's number, which the scripts name it by (kept at `0x43c` in the file's object): 10000 in `HD.MMP` and `HD.MMA`, 3000 in `Mummy.MMF`, 1000 in `Mummy_01.MMF`, 2000 in `Mummy_02.MMF`, else 0 |
| `0x1a` | 4 | A time stamp (kept at `0x440`) |
| `0x1e` | 4 | A second time stamp (kept at `0x444`): the same as the first in all but `HD.MMA` and `Mummy.mms` |
| `0x22` | 2 | The number of entries, *n* |
| `0x24` | 4 × (*n* + 1) | Each entry's offset in the file. The last is the file's size, so an entry runs to the next one's offset |

The program accepts a file only if one of its two time stamps is the
one it holds for the file's kind and number, else it gives "Bad time
stamp for ... resource file"
([systems/running.md](../systems/running.md#the-resource-files-time-stamps)).
Where the two differ, the program's value is the second.

The program reads the two stamps only for that check, and its header
writer puts both back as they were (`0x418390`, `0x418413`) *(from the
code)*. They count seconds, from a start not known: the scripts' with
their top bit cleared, they run in the order the files were finished,
from `HD.MMA` and `HD.MMP` through the films and `Mummy.MMA` to
`Mummy.MMP`, then `Mummy_02.MMF` and the scripts. The sounds' and
pictures' files are in the order of their newest entries' dates,
September 4th to 18th, 2001. Where the two differ, the first is the
later: by 7 hours 43 minutes in `HD.MMA` and by 33 hours 54 minutes in
the scripts. So the first would be when the file was last written, and
the second the stamp of a version the program was built for, kept when
the file was written again *(inferred)*. The scripts' two stamps both
have their top bit set, which no other file's have.

The start they count from is no common clock's. A file is stamped no
earlier than its newest entry's date, so each stamp gives the earliest
the start can be: 13 March 1977, 23:03, by `HD.MMP`'s, the latest of
the four sound and picture files'. Taking that start, `HD.MMA` was
stamped 2.7 days after its newest entry, `Mummy.MMP` 5.6 and
`Mummy.MMA` 7.6 *(inferred)*.

### Names and times

Read at `0x418a60`, after the offsets, in pictures, sounds and films.
The scripts have none.

| Size | Field |
|---|---|
| 2 | 0, or the program refuses the file |
| 32 × *n* | Each entry's name, padded with zeros: `AhmedSzALips_01`, `GLBLcursorPawOpen_0004.PICT`, `BDtravelFirst.flm` |
| 4 × *n* | Each entry's time, in seconds since 1 January 1904: between March and September 2001 in the pictures and sounds, 0 in the films and in 32 pictures |

The kind's own table follows, then the entries.

### The checksum

Built at `0x428580` and run at `0x4285c0`. It works as a CRC-32 does,
high bit first, from 0, with no final inversion, a byte at a time:
`crc = crc << 8 ^ table[(crc >> 24) ^ byte]`. But its table is its own:
entry *i* is 0x04C11DB7 shifted left by each bit set in *i*, XORed
together. A true CRC's table differs from it in entries with bit 6 or 7
set, so the result isn't CRC-32/MPEG-2's: for the bytes `123456789` it
is `96fc4b4b`, where CRC-32/MPEG-2 gives `0376e6e7`.

The program checks it only when the file is opened with a flag that
asks for it (kept at `0x42f` in the file's object). The pictures are
opened without it (`0x421ec0`, through `0x413230` and `0x417bc0`), so in
play their checksums aren't checked.

## In Reluva

- `src/engines/scoobydoo/formats/mmfw.cpp` (`ResourceFile`) reads the
  header, the offsets, and the names and times, checks the offsets
  against the file's size, and reads an entry, the kind's own table or
  the checksum when asked. Each kind's reader is on its own page.
- `reluva-tool scoobydoo mmfw-list <file>` lists the header and the
  entries, `reluva-tool scoobydoo mmfw-extract <file> <folder>` writes
  the entries out as files, and `reluva-tool scoobydoo mmfw-check
  <file>...` checks the checksums.

## Sources and checks

- **Where the facts come from:** `Scooby.exe`'s readers, at the
  addresses given, read with `reluva-tool pe-disasm`; the nine files
  compared with each other.
- **How it was checked:** every file on the GSP CD opened, and each
  one's checksum matched; `scoobydoo.unit.mmfw` on bytes built in the
  test.

## Open questions

- What the time stamps count from, past it being about March 1977, and
  what the scripts' top bit marks.
