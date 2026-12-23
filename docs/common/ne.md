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

It's read, not run: entry points and relocations aren't taken in, and
packed segments aren't unpacked.

## The format

A DOS program comes first; the word at 0x3c of its header leads to `NE`.
From there:

| Offset | Contents |
|---|---|
| 0x0c | flags; 0x8000 a library |
| 0x1c, 0x1e | how many segments, how many modules imported |
| 0x20 | the size of the non-resident names |
| 0x22, 0x24, 0x26 | where the segment table, the resources and the resident names are, from `NE` |
| 0x28, 0x2a | where the module references and the imported names are, from `NE` |
| 0x2c | where the non-resident names are, from the file's start |
| 0x32 | the shift that turns a segment's place into bytes; 0 stands for 9 |
| 0x36 | the system it's for; 2 is Windows |
| 0x3e | the Windows version, the major number in the high byte |

**Names** are a length byte and then the characters. The first resident
name is the module's, the first non-resident one its description.

**A segment** is four words: its place (shifted; 0 for none), its size in
the file, flags (1 data, 0x100 relocations) and its size in memory. A
size of 0 stands for 64 KB.

**The resource table** starts with a shift of its own. Then, for each type:
the type, how many, 4 bytes, and 12 bytes a resource: place and size
(both shifted), flags, its number or name, 4 bytes. A type of 0 ends them.
Types and names with their top bit set are numbers; others are offsets
from the table to a name. If the resource table and the resident names are
at one place, there are no resources.

**String tables** (type 6) hold 16 strings each: resource `n` has those
numbered from `(n - 1) x 16`.

## Sources and checks

- **Confidence:** published: Microsoft's Executable-File Header Format,
  in its [Knowledge Base](https://jeffpar.github.io/kbarchive/kb/065/Q65260/)
  and the Windows 3.1 SDK.
- **Checked** by `common.unit.windows_formats` on a file built in the test,
  whole and cut at every length, and on Wine's font files.

## Used by

- [Windows' fonts](graphics/windows-fonts.md) in `.fon` files.
- The launcher, for a 16-bit program's [icon](graphics/icons.md).
