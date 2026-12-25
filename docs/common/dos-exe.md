# DOS programs (.EXE)

## What it is

Programs in DOS's MZ format, as they are in a file, and as DOS loads them.
A game may keep tables in its own, and have it packed with Microsoft's
EXEPACK.
`src/common/dos_exe.cpp` (`reluva::readDosProgram`) reads one, for the data
in it. Nothing runs it.

## What Reluva supports

- A program's image, its relocations, and where it starts and has its
  stack.
- EXEPACK's packing undone, for its header of 16 bytes.
- Not another EXEPACK's header, which is a word longer, nor other packers:
  such a program is read as it is in the file, packed.

What follows the program in its file is left out.

## The format

Numbers are little-endian, 16 bits each. A segment is 16 bytes, counted
from the image's start.

| Offset | Field |
|---|---|
| 0 | `MZ` |
| 2 | Bytes used of the last page of 512, 0 for all |
| 4 | Pages |
| 6 | How many relocations |
| 8 | The header's size, in 16 bytes: the image starts there |
| 14, 16 | The stack's segment and offset |
| 20, 22 | The start's offset and segment |
| 24 | Where the relocations are: an offset and a segment each |

### EXEPACK

The program starts in the packer's own segment, just after its header:

| Offset | Field |
|---|---|
| 0, 2 | The program's own start: offset, segment |
| 4 | Used while unpacking |
| 6 | The size of this header, the unpacking code and the relocations |
| 8, 10 | The program's own stack: offset, segment |
| 12 | The size unpacked, in 16 bytes |
| 14 | `RB` |

The packed bytes are the image up to this header, and are read from the
end back, after bytes of `0xff` that fill the last 16. Each item ends with
its kind, before that a length, and before that its bytes:

| Kind | What |
|---|---|
| `0xb0` | A run: one byte, that many times |
| `0xb2` | A copy: that many bytes |

A kind's lowest bit marks the last item. What's before it was never packed.

The relocations follow the text `Packed file is corrupt`: 16 lists, a count
and that many offsets each, the first for segment 0 and each next one
`0x1000` on.

## Sources and checks

- **Where the facts come from:** the MZ header is widely published, by
  [the MS-DOS Encyclopedia](https://www.pcjs.org/documents/books/mspl13/msdos/encyclopedia/appendix-k/)
  among others. EXEPACK's parts were read from its unpacking code, as it is
  in Test Drive's programs *(from the code)*. `RB` and the two kinds with
  their last bit are also in
  [OS/2 Museum's account of it](https://www.os2museum.com/wp/exepack-and-the-a20-gate/).
  That some headers are a word longer is from the description of
  [unEXEPACK](https://github.com/w4kfu/unEXEPACK), whose code wasn't read,
  nor another unpacker's.
- **How it was checked:** `common.unit.dos_files` reads programs made in
  the test, packed and not, damaged, and cut short. Test Drive's
  `TDEGA.EXE` and `TD.EXE` unpack to their ends, with every relocation
  inside *(confirmed)*.
- **Confidence:** published unless marked.

## Open questions

- What the longer header's extra word is for. A program that has one would
  settle it.

## Used by

- **`testdrive`**: the tables in the game's program
  ([tdega-exe.md](../engines/testdrive/formats/tdega-exe.md)).
