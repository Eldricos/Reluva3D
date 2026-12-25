# DOS programs (MZ), and EXEPACK

## What it is

The `.EXE` of MS-DOS, whose header starts with the letters `MZ`, and the
packing Microsoft's linker and its `EXEPACK` could give one: a program that
unpacks itself in memory as it starts. `src/common/mz.cpp` (`parseMz`)
reads both. `reluva-tool mz-info` prints what a program needs to start, and
writes out its memory; `reluva-tool mz-disasm` shows its instructions.

## What Reluva supports

- A program's bytes as they are in memory, its relocations, and where it
  starts and its stack is.
- One packed by EXEPACK, unpacked, with its own start, stack and
  relocations. Of EXEPACK's versions, those with a header of 18 bytes; a
  program packed by another is refused.

Not running one, nor overlays, which are left out.

## The format

Numbers are 16-bit and little-endian. A paragraph is 16 bytes. Segments
count from where the program is loaded, and wrap round: 0xfff0 is 256 bytes
below it.

### The header

| Offset | Contents |
|---|---|
| 0x00 | `MZ` |
| 0x02 | the bytes used of the last page; 0 for all |
| 0x04 | how many pages of 512 bytes the file is, this header with them |
| 0x06 | how many relocations |
| 0x08 | the header's size, in paragraphs |
| 0x0a, 0x0c | the least and the most memory to have after it, in paragraphs |
| 0x0e, 0x10 | the stack: segment, offset |
| 0x12 | a checksum, seldom filled in |
| 0x14, 0x16 | where it starts: offset, segment |
| 0x18 | where the relocations are in the file |
| 0x1a | the overlay's number; 0 for the program |

The program follows the header, to the end of the last page. Anything after
that isn't loaded.

**A relocation** is the offset and segment of a word in the program that
holds a segment: the one it's loaded at is added to it.

### EXEPACK

The packed program is the packed data, then a segment of EXEPACK's own,
where the program starts: a header, the code that unpacks, the message
`Packed file is corrupt`, and the relocations.

| Offset | EXEPACK's header |
|---|---|
| 0 | where the program really starts: offset, segment |
| 4 | room for its code to work in |
| 6 | the size of EXEPACK's part, in bytes |
| 8 | the program's stack: offset, segment |
| 12 | the program's size unpacked, in paragraphs |
| 14 | the paragraphs between the packed data and this header, and 1 |
| 16 | `RB` |

The offset the packed program starts at is the header's size.

**The packed data** is read from its end down, and written from the end of
the program down, in the same memory. Up to 15 bytes of 0xff at its end
only fill its last paragraph. Then come blocks, in memory order:

| Block | Its bytes |
|---|---|
| A run | the byte, how many (16 bits), 0xb0 |
| A copy | the bytes, how many (16 bits), 0xb2 |

The last block read has its lowest bit set (0xb1, 0xb3). What's below it in
memory was never packed, and stays as it is.

**The relocations** are 16 lists, for 64 KB of the program each: how many,
and then the offset of each in those 64 KB.

## Sources and checks

- **Where the facts come from:** the ModdingWiki's descriptions of
  [EXE files](https://moddingwiki.shikadi.net/wiki/EXE_Format) and of
  [EXEPACK](https://moddingwiki.shikadi.net/wiki/Microsoft_EXEPACK), and
  EXEPACK's own code at the start of *Where in Time is Carmen Sandiego*'s
  program, followed. What stays below the last block is from that code.
- **How it was checked:** `common.unit.dos_programs` reads a program made
  in the test, plain and packed, whole, cut short and damaged. That game's
  two programs, 118,288 and 10,240 bytes unpacked, come out as a separate
  prototype unpacked them, to the byte, with 1,798 and 8 relocations, and
  their code reads as whole functions.
- **Confidence:** published unless marked.

## Used by

- **`carmen`**: the texts and the font in its program
  ([program.md](../engines/carmen/formats/program.md)).
