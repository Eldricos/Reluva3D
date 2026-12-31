# Mysterious Journey II: the CDs' cabinets (`Data.gip`, `.001`, `.002`)

> **Status:** partial · **Code:** none yet · **Checked on:** English 1.01, all three CDs · **Confidence:** confirmed unless marked

## Overview

The game's files on the CDs, packed by its installer, Ghost Installer:
one set of three Microsoft cabinets, one on each CD, disguised.

## Layout

### The disguise

Every byte of the cabinet is XORed with 0x8d. A trailer of 34 bytes
follows, which isn't:

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | 0 |
| 0x04 | 4 | The whole file's size, with the trailer |
| 0x08 | 4 | 1 in `Data.gip`, 0 in the others |
| 0x0c | 4 | 1,354 in `Data.gip`, the size of `db.pdb`; 0 in the others |
| 0x10 | 4 | 0 |
| 0x14 | 4 | Unknown: 0xabc4c283 in `Data.gip`, 0 in the others |
| 0x18 | 4 | 0 |
| 0x1c | 6 | `GIPEND` |

### The cabinets

As Microsoft describes them: version 1.3, each naming the one before and
after it, files running on from one to the next. All is packed with LZX,
with a window of 2^15 bytes. The first cabinet's first folder holds only
`db.pdb`. The rest is 25 of the install's files, under
`data\{57067640-4AD4-49BC-8706-272C250BF26A}\0\`.

`ReadMe.txt`, `AdventureCompany.url`, `INSTALL.LOG` and `Uninstall.exe`
aren't there. The installer must have or make them *(inferred)*.

### Calls near the end of a block

LZX changes the operand of each x86 call (`E8`) before packing, and the
unpacker changes it back, in blocks of 32 KB. Where an `E8` is at 32,758
of a block, 10 bytes before its end, cabextract and 7-Zip leave its
operand as it was packed, and the installed files have it changed back:
12,000,000 more. Those are all the bytes that differ, 121 in `Game.rez`
and 100 in `Worlds.rez`. The installed ones are right, as they are what
Windows' own unpacker made *(inferred)*.

## In Reluva

Not read yet: the plan's phase 5 ([PLAN.md](../PLAN.md)). The cabinets'
reader is to be shared code, with a page of its own.

## Sources and checks

- **Where the facts come from:** the three files' bytes, and Microsoft's
  published descriptions of cabinets and LZX.
- **How it was checked:** with the disguise taken off, cabextract and
  7-Zip unpacked the set, run as programs. Of the 25 files, 23 are the
  install's byte for byte; the other two differ as above. Every difference
  was found to follow an `E8` at 32,758 of a block.

## Open questions

- The exact limit past which an `E8` is left alone, and whether it depends
  on the operand.
- What `db.pdb` holds, and whether `ReadMe.txt` can be had from
  `Setup.exe`.
