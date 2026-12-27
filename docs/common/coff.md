# DJGPP's COFF programs

## What it is

The program format of DJGPP v2, the GNU compiler for DOS: a 386 COFF
image with a.out's ZMAGIC optional header, after a small real-mode stub
(go32) that loads it under a DPMI host, or on its own. Read by
`src/common/coff.cpp` (`parseCoff`); [the DOS machine](dos/machine.md)
loads and runs one as its stub would ([DJGPP programs](dos/djgpp.md)).

## What Reluva supports

- **The stub**: its size from the MZ header, 512-byte blocks less what
  the last one lacks, where the COFF image starts; and its information
  block at the end of the MZ header, known by its "go32stub, v 2.0" mark,
  its 54h bytes kept.
- **The file header**: the 386's magic (014Ch), the section count, the
  optional header's size.
- **The optional header**: ZMAGIC (010Bh) and the entry point.
- **The sections**: each name, address, size, its bytes' place in the
  file and its flags: text (20h), data (40h) and bss (80h), which has
  no bytes stored.

Not read: the symbol table, relocations and line numbers (a linked
program has none it needs), the time stamp and the flags.

## The format

Offsets in the COFF headers are from the image's start, after the stub;
so are the sections' file offsets.

| Header | Bytes | Fields |
|---|---|---|
| File header | 20 | 00h magic, 02h sections, 04h time, 08h symbols' offset, 0Ch symbols, 10h optional header's size, 12h flags |
| Optional header | 28 | 00h magic, 02h version, 04h text's size, 08h data's, 0Ch bss's, 10h entry, 14h text's start, 18h data's |
| Section header | 40 | 00h name (8), 08h physical address, 0Ch virtual address (the same), 10h size, 14h data's offset, 18h relocations', 1Ch line numbers', 20h relocations, 22h line numbers, 24h flags |

Each section is at its address in the program's own space, which
starts at 0. DJGPP links its text from 10A8h: the image's first 1000h
bytes are left out of the program's space, so a null pointer faults.

## Sources and checks

- **Where the facts come from:** DJGPP's documentation:
  [its COFF pages](https://www.delorie.com/djgpp/doc/coff/) (the
  headers, the magic numbers, the flags) and
  [its EXE page](https://www.delorie.com/djgpp/doc/exe/) (the stub's
  size, where the image starts).
- **Confidence:** published, but for the information block's place at
  the end of the MZ header *(seen, not traced)*, in Quake's `QUAKE.EXE`,
  where the stub's header is 512 bytes.
- **Checked** by `common.unit.dos_machine` ("djgpp program") on a
  program built in the test, and on Quake's shareware `QUAKE.EXE`.

## Used by

[The DOS machine](dos/djgpp.md), and
[the classifier of DOS programs](dos-programs.md), which tells them
apart by the same marks.
