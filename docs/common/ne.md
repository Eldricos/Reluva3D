# 16-bit Windows executables (NE)

## What it is

The "New Executable" format of Windows 1 to 3.1: programs, DLLs, and font
files (`.fon`), which are DLLs holding nothing but resources. Read by
`src/common/ne.cpp` (`parseNe`). `reluva-tool ne-info` prints what a file
holds.

## What Reluva supports

- The module's name and description, the Windows version it's for, its
  segments and the modules it imports from.
- Its resources by type and number or name, and its string tables.
- Its entry points and the names they're exported by, its relocations, how
  it starts, and its segments' bytes, iterated ones written out.

Running one is for [the loader](x86/ne-loader.md).

## The format

A DOS program comes first; the word at 0x3c of its header leads to `NE`.
From there:

| Offset | Contents |
|---|---|
| 0x04, 0x06 | where the entry table is, from `NE`, and its size |
| 0x0c | flags; 1 one automatic data segment, 2 one for each instance, 0x2000 linked with errors, 0x8000 a library |
| 0x0e | the automatic data segment; segments are numbered from 1 |
| 0x10, 0x12 | the bytes of local heap and of stack to add to it |
| 0x14, 0x16 | where it starts: offset, segment |
| 0x18, 0x1a | its stack: offset, segment |
| 0x1c, 0x1e | how many segments, how many modules imported |
| 0x20 | the size of the non-resident names |
| 0x22, 0x24, 0x26 | where the segment table, the resources and the resident names are, from `NE` |
| 0x28, 0x2a | where the module references and the imported names are, from `NE` |
| 0x2c | where the non-resident names are, from the file's start |
| 0x32 | the shift that turns a segment's place into bytes; 0 stands for 9 |
| 0x36 | the system it's for; 2 is Windows |
| 0x3e | the Windows version, the major number in the high byte |

**Names** are a length byte and then the characters. The first resident
name is the module's, the first non-resident one its description. After
each comes a word, the ordinal of the entry with that name, or 0 for those
two; an empty name ends them.

**A segment** is four words: its place (shifted; 0 for none), its size in
the file, flags (1 data, 8 iterated, 0x100 relocations) and its size in memory. A
size of 0 stands for 64 KB. An iterated one's bytes in the file are blocks,
each two words, how many times and how many bytes, and then the bytes; that
there may be more than one block is *(inferred)*.

**The entry table** gives ordinals from 1 their places, in bundles: how
many, then a segment for them all. Segment 0 skips so many ordinals. For
0xff, each entry is 6 bytes: flags, `INT 3Fh`, its segment, its offset. For
others it's 3: flags and offset. The flags are 1 exported and 2 for using
the one automatic data segment. A bundle of none ends it.

**Relocations** follow a segment's bytes: a word, how many, and 8 bytes
each:

| Offset | Contents |
|---|---|
| 0 | what goes there: 0 the low byte, 2 the segment, 3 offset and segment, 5 the offset |
| 1 | what it's the address of; 4 more if it's added to what's there |
| 2 | the first place, in the segment |
| 4 | two words, by the byte at 1 |

What the words are:

| Kind | First | Second |
|---|---|---|
| 0, in the module | the segment | the offset in it |
| 0, with a first word of 0xff | | the ordinal of the entry |
| 1, imported | the module, from 1 | its ordinal |
| 2, imported | the module, from 1 | where its name is in the imported names |
| 3, an x87 instruction | 1 to 6 | 0 |

If it isn't added, what's there is the offset of the next place that gets
the same, and 0xffff ends the chain.

The x87 instructions in the file are real ones. Their relocations tell
Windows where to put interrupts for an emulator, on a machine without a
coprocessor. *(inferred)* from Open Watcom's files, where every place holds
an x87 instruction or `NOP`, `FWAIT`.

**The resource table** starts with a shift of its own. Then, for each type:
the type, how many, 4 bytes, and 12 bytes a resource: place and size
(both shifted), flags, its number or name, 4 bytes. A type of 0 ends them.
Types and names with their top bit set are numbers; others are offsets
from the table to a name. If the resource table and the resident names are
at one place, there are no resources.

**String tables** (type 6) hold 16 strings each: resource `n` has those
numbered from `(n - 1) x 16`.

## Sources and checks

- **Confidence:** published, unless marked: Microsoft's Executable-File
  Header Format, in its
  [Knowledge Base](https://jeffpar.github.io/kbarchive/kb/065/Q65122/) and
  the Windows 3.1 SDK; and, for iterated segments, appendix K of the
  [MS-DOS Encyclopedia](https://www.pcjs.org/documents/books/mspl13/msdos/encyclopedia/appendix-k/).
- **Checked** by `common.unit.windows_formats` on a file built in the test,
  whole and cut at every length, and on Wine's font files; and by
  `common.unit.ne_loader`, the same way, for entry points, relocations and
  iterated segments. A program and a DLL made with Open Watcom 1.9 read as
  its own linker maps say.

## Used by

- [Windows' fonts](graphics/windows-fonts.md) in `.fon` files.
- [The loader](x86/ne-loader.md) of 16-bit programs.
- The launcher, for a 16-bit program's [icon](graphics/icons.md).
