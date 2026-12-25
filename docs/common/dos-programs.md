# DOS programs (MZ) and EXEPACK

## What it is

The `.EXE` files of DOS, from their first two letters, and Microsoft's
EXEPACK, the packing its linker could put on them. Read by
`src/common/dos_program.cpp` (`readDosProgram`). `reluva-tool dos-info`
prints what a file holds, and writes it out as it is in memory.

## What Reluva supports

- The program's bytes as they are in memory, its relocations, and where it
  starts and has its stack, all as if it were loaded at segment 0.
- Programs packed by EXEPACK, given unpacked.
- **Not supported:** other packers (LZEXE, PKLITE, DIET): what's given is
  the packed program. What follows a program in its file (overlays, symbols)
  is left out.

Running one isn't supported.

## The format

### MZ

Little-endian words:

| Offset | Contents |
|---|---|
| 0x00 | `MZ` |
| 0x02 | how many bytes of the last page are used; 0 for all |
| 0x04 | the size of the program with its header, in pages of 512 bytes |
| 0x06 | how many relocations |
| 0x08 | the header's size, in paragraphs of 16 bytes |
| 0x0a, 0x0c | how much memory it needs after it, and how much it would like |
| 0x0e, 0x10 | its stack: segment, offset |
| 0x12 | a checksum, seldom right |
| 0x14, 0x16 | where it starts: offset, segment |
| 0x18 | where the relocations are |

Each relocation is two words, an offset and a segment: a place in the
program holding a segment, to which DOS adds the one the program is loaded
at.

### EXEPACK

A packed program is the packed bytes, then a segment of its own with a
header, the unpacking code, the message `Packed file is corrupt`, and the
relocations. The program starts at the code, right after the header:

| Offset | Contents |
|---|---|
| 0x00, 0x02 | where the real program starts: offset, segment |
| 0x04 | filled in as it runs |
| 0x06 | the size of this segment in bytes, relocations included |
| 0x08, 0x0a | the real stack: offset, segment |
| 0x0c | the unpacked size in paragraphs |
| 0x0e | in the longer header only: 1 more than how many paragraphs lie between the packed bytes and this header |
| 0x0e or 0x10 | `RB` |

**The packed bytes** are read from the end down, and unpacked in the same
memory, from the end down too. Bytes of 0xff at the end are padding. Then
come blocks, each with these from its end down:

- what to do: 0xb0 fill, 0xb2 copy; 1 more for the last block;
- a word, how many bytes;
- for a fill the byte, for a copy the bytes.

What lies below the last block is in place already.

**The relocations** are sixteen lists, one for each 64 KB of the program:
how many, then their offsets in it.

## Sources and checks

- **Where the facts come from:** the ModdingWiki's pages for
  [the MZ header](https://moddingwiki.shikadi.net/wiki/EXE_Format) and
  [EXEPACK](https://moddingwiki.shikadi.net/wiki/Microsoft_EXEPACK), which
  has the longer header. The shorter one is by the unpacking code of
  `EGACLUE.EXE`, from Clue: Master Detective
  ([program.md](../engines/cluemd/research/program.md#the-packing)): the
  same but for that word.
- **How it was checked:** `common.unit.dos_program` reads programs built in
  the test, plain and packed, with either header, cut at every length and
  with every byte changed. The three packed programs of Clue: Master
  Detective have the shorter header, and give the same as an unpacker
  written apart from this one, in Python. No program with the longer header
  has been tried.
- **Confidence:** published for MZ and the longer header, from the code for
  the shorter.

## Used by

- **`cluemd`**: the text and the board in the player's own `EGACLUE.EXE`
  ([program.md](../engines/cluemd/research/program.md)).
