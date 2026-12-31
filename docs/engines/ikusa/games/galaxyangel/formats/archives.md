# Galaxy Angel: archives (`.pak`, `.p00`...)

> **Status:** decoded · **Code:** none yet · **Checked on:** version 1.00, all 12 archives · **Confidence:** confirmed unless marked

## Overview

Nearly everything the game reads is in 12 archives, `Dat\gadat000` to
`gadat042`. Each has an index, `.pak`, and its data in volumes of up to
128 MiB, `.p00`, `.p01`... An entry is found by a number made from its
name; the names themselves aren't kept.

The [movies](movies.md) are called `.pak` too, but aren't archives.

## Layout

### The index

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `IPF ` |
| 4 | 4 | number of entries |
| 8 | 12 each | the entries, in order of their id |

| Offset | Size | An entry's field |
|---|---|---|
| 0 | 4 | id |
| 4 | 4 | where it is: the volume in the top 4 bits, the offset in it in the other 28 |
| 8 | 4 | its size there |

### An entry's id

`MakeFileID`, in `IksBase.dll` (0x62005240). The name is made lower case
with `CharLowerBuffA`, so by the PC's own code page. Then, for each byte
`c`, taken as signed, with `sum` and `e` starting at 0:

1. `sum` = `sum` + `c`
2. `e` = `e` x 256 + `c`, in 32 bits
3. if any of the top 9 bits of `e` is set, `e` = `e` mod 0xfff9d7

The id is the low 8 bits of `sum`, then the 24 of `e`. All 9,926 names
found in the tables and scripts are ASCII, so the code page makes no
difference to them.

### A compressed entry

`IksBase.dll`, 0x62015e70. An entry that starts with `Z0` is compressed.
These two numbers are the only big-endian ones:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | `Z0` |
| 2 | 4 | its size once unpacked, big-endian |
| 6 | 4 | the CRC-32 of that, big-endian |
| 10 | | raw deflate (RFC 1951) |

### What the archives hold

By the first bytes of each entry:

| Archive | Entries | What |
|---|---|---|
| `gadat000` | 33 | [tables](tables.md), `ga_base.tbl` among them, which names much of the rest |
| `gadat001` | 330 | 318 [scripts](scripts.md), 12 tables |
| `gadat002` | 425 | 331 tables, 94 models (`xof `): the battles' *(inferred)* |
| `gadat010` | 43 | music: WAV, IMA ADPCM, 44,100 Hz stereo; 72 minutes |
| `gadat011` | 12,728 | voices: WAV, 22,050 Hz mono; about 16 hours. 12,721 are IMA ADPCM, one Microsoft ADPCM, and 6 plain at 44,100 Hz |
| `gadat012` | 159 | sound effects: WAV, 22,050 Hz mono; 153 Microsoft ADPCM, 6 IMA |
| `gadat020` | 3,517 | 1,980 models (`xof `), 876 tables, 661 textures (`BM8`, `BM6`, `DDS `) |
| `gadat030` | 328 | backgrounds (`TBM `) |
| `gadat031` | 511 | portraits, 32-bit (`T32 `) |
| `gadat032` | 2,177 | the screens' pictures, 32-bit: `T32 `, `TBM `, and 502 entries of `RAT `, `PRM ` and `TAN ` |
| `gadat041` | 511 | the portraits again, 16-bit (`1555`) |
| `gadat042` | 2,178 | the screens' pictures again, 16-bit (`4444`, `1555`) |

Models are [DirectX's `.x`](../../../../../common/x-files.md). 7,275 of the
22,940 entries are compressed: all of `gadat000`, `001`, `030`, `031`,
`032`, `041` and `042`, and the tables of `002` and `020`.

## Behaviour

The game opens an entry as `dat\gadat000.pak+ga_base.tbl`, with
`mmioOpenA`. `IksBase.dll` gives Windows a procedure of its own for such
names (0x62006aa0), under the codes `IPF ` and `PAK `, with
`mmioInstallIOProcA`. So the reads, seeks and compression are hidden
behind Windows' own file calls.

`ga_base.tbl` is looked for as a file of its own first,
`dat\ga_base.tbl`, which no install has.

## In Reluva

The game's own code reads them, through Windows' file calls, which
[ask its procedure](../../../../../common/x86/windows.md#windows-xps-calls-providexpcalls).
Reluva has no reader of its own yet.

## Sources and checks

- **Where the facts come from:** `IksBase.dll`, at the addresses given,
  and the files.
- **How it was checked:** a script read every one of the 22,940 entries.
  Each compressed one unpacks to the size it says, with the CRC-32 it
  says. The ids of 9,926 names found in the tables and scripts are in the
  indexes.

## Open questions

- The layouts of the pictures (`T32 `, `TBM `, `BM8`...) and of the
  entries that go with them (`RAT `, `PRM `, `TAN `).
