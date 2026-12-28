# 32-bit LE and LX programs

## What it is

The Linear Executable formats: LX, OS/2 2's, and LE, the older one that
Watcom's linker writes for DOS extenders such as DOS/4GW, PMODE/W and
DOS/32A, and Windows' VxDs. Read and loaded by `src/common/le.cpp`
(`parseLe`, `readLeFixups`, `readLeObject`, `loadLe`); `reluva-tool
le-info` prints a program's header, objects, start and fixups.

## What Reluva supports

- Finding the header at the file's start, or by an MZ stub's e_lfanew;
  for a program bound to its DOS extender, the first stub that leads to
  one, past the extender's own program.
- The header's fields, the object and page tables (LE's and LX's), the
  resident and non-resident names, the entry table, the imported modules'
  names, and the fixup page and record tables, every kind of target.
- An object's bytes as the file has them, and every object loaded at its
  own address or others, with the internal and entry-table fixups applied
  (selectors given by the caller, for the fixups that want them, and
  with `LeLoadOptions::bases` each selector's base).
- Fixups to imports, by name or ordinal, filled in by the caller's
  `LeLoadOptions::import` from the module's and procedure's names; the
  DOS machine serves Glide's this way ([DOS Glide](dos/glide.md)). One
  the caller doesn't give is refused, as DOS has no modules of its own,
  and so is one wanting an import's selector.
- Refused: iterated and compressed pages, and packed programs, naming
  the packer where its mark is known ([below](#packed-programs)).
- Not read: the resource table, module directives, per-page checksums,
  debug information, and the parameter typing of an entry bundle (its
  size isn't given, so the entries end there).

## The format

**The stub.** A DOS program first; the dword at 0x3c of its header (e_lfanew) is where the header is, from the stub's
start. A program bound to DOS/4GW is the extender's own MZ program, then
the program's stub and the rest; e_lfanew, the data pages' offset and the
non-resident names' are all from that stub, not the file's start.
`DEEP.EXE`'s stub is at 0x352a4, its header at 0x37cf4
([Harbinger's executable](../engines/stharbinger/formats/executable.md)).
That the non-resident names' offset is from the stub too is
*(inferred)*.

**The header.** `LE` or `LX`, then a byte each for the byte and word
order and a dword format level, all 0. From the header's start:

| Offset | Contents |
|---|---|
| 0x08, 0x0a | the processor (1 286, 2 386, 3 486), and the system (1 OS/2, 2 Windows, 3 DOS 4, 4 Windows 386) |
| 0x0c, 0x10 | the module's version and flags |
| 0x14 | how many pages |
| 0x18, 0x1c | where it starts: an object from 1 and an offset in it |
| 0x20, 0x24 | its stack, the same way |
| 0x28 | the page size |
| 0x2c | LX: the shift for pages' places; LE: the last page's size |
| 0x30, 0x38 | the sizes of the fixup and loader sections |
| 0x40, 0x44 | where the object table is, from the header, and how many objects |
| 0x48 | where the page table is |
| 0x50, 0x54 | the resource table, and how many |
| 0x58, 0x5c | the resident names and the entry table |
| 0x68, 0x6c | the fixup page table and the fixup records |
| 0x70, 0x74 | the imported modules' names, and how many |
| 0x78 | the imported procedures' names |
| 0x80 | the data pages, from the stub |
| 0x88, 0x8c | the non-resident names, from the stub, and their size |
| 0x94 | the object with the automatic data |
| 0xa8, 0xac | the heap's size, and LX's stack's |

**An object** is 24 bytes: its size in memory, the address it asks for,
flags, its first page (from 1) and how many. The flags: 1 readable, 2
writable, 4 executable, 8 resource, 0x10 discardable, 0x20 shared, 0x40
preloaded, 0x80 invalid, 0x100 zero-filled, 0x2000 32-bit. An object's
`k`th page is `k` times the page size into it; what's past the pages is
zeros.

**A page** in LX is 8 bytes: a dword, its place from the data pages after
the shift; a word, its size in the file; a word, its kind (0 stored, 1
iterated, 2 invalid, 3 zero-filled, 4 a range, 5 compressed). In LE it's
4 bytes: a page number from 1 in three bytes, the high byte first, and
the kind. Page `n` is `n - 1` page sizes from the data pages, and as long
as the page size, but the last, which is the header's last page size.
That LE's kinds are LX's is *(inferred)*: Watcom's programs have only 0.

**Names**, resident and non-resident: a length byte, the characters, a
word ordinal; an empty name ends them. The first resident one is the
module's name, the first non-resident one its description. The imported
modules' names are length and characters only, numbered from 1.

**The entry table** is bundles: how many, a type, and but for type 0 a
word: the object (a forwarder's bundle has a reserved word there). Type 0
skips that many ordinals. Each entry starts with a flags byte (1 exported,
2 shared data); type 1's has a 16-bit offset, type 2's a 16-bit offset
and a call gate's selector, type 3's a 32-bit offset, type 4's a module
and a 32-bit ordinal or name's offset. A count of 0 ends it. For LE the
same is *(inferred)*.

**Fixups.** The fixup page table has a dword for each page and one more:
where the page's records start in the record table, and the next's where
they end. A record:

| Field | Contents |
|---|---|
| byte | what goes there (the low four bits: 0 a byte, 2 a 16-bit selector, 3 a 16:16 pointer, 5 a 16-bit offset, 6 a 16:32 pointer, 7 a 32-bit offset, 8 32-bit self-relative); 0x10 an alias; 0x20 a list of places |
| byte | flags: the low two bits are the target (0 an object and offset, 1 an import by ordinal, 2 by name, 3 an entry); 4 an additive, 0x10 a 32-bit offset or ordinal, 0x20 a 32-bit additive, 0x40 a 16-bit object or module, 0x80 an 8-bit ordinal |
| word or byte | the place in the page, signed; or, with 0x20, how many places |
| target | an object or module (a byte, or a word with 0x40); then an offset (not for a selector), an ordinal or a name's place; or, for an entry, its ordinal |
| additive | with 4, for imports and entries |
| words | with 0x20, the places |

A fixup that crosses the page's end is in both pages' records, the second
time at a place before the page's start. A 32-bit self-relative fixup is
the target less the address after its four bytes. A 16-bit offset, and
a 16:16 pointer's, is the target's address less its object's base from
`LeLoadOptions::bases`: 0 for a flat object, so the low half of its
address, and the object's own first byte for a 16-bit one, which has a
segment of its own. A 32-bit offset is always the address, as flat code
reaches a 16-bit object through the flat segments. That is
*(inferred)*, and GTA's 3dfx demo, whose 16-bit thunk is reached both
ways, runs with it ([DOS Glide](dos/glide.md)).

### Packed programs

`findExePacker` (`src/common/exe_packer.cpp`) knows these marks, all
*(guessed)*: plain strings the packers leave in what they write, none
checked here on a packed file.

| Packer | Mark |
|---|---|
| LZEXE | `LZ09` or `LZ91` at 0x1c of the MZ header |
| PKLITE | `PKLITE` in the first 0x200 bytes (its copyright, unless packed with `-e`) |
| EXEPACK | `Packed file is corrupt`, its unpacker's message, in the MZ program |
| DOS/32A's LC | `LC` where e_lfanew leads |
| UPX | `UPX!` anywhere |

`parseLe` looks for UPX's from the header on; the others are of the stub,
which may be packed when the program isn't.

## Sources and checks

- **Confidence:** published, unless marked: IBM's *LX - Linear eXecutable
  Module Format Description*, for LX and the fields LE shares; the MZ
  header's e_lfanew from Microsoft's description of the NE format
  ([ne.md](ne.md)). LE's page table, the last page's size and the fields
  from the stub are as Harbinger's reader of `DEEP.EXE` found them
  ([its page](../engines/stharbinger/formats/executable.md)), and are
  confirmed on that file's two objects and 8,431 internal fixups.
- **Checked** by `common.unit.le` on LE and LX programs built in the test
  (`tests/support/le_writer.h`): found behind an extender, every table
  read, loaded at their own addresses and others, selectors, entries and
  imports with no answer, iterated, compressed and UPX-packed ones refused, and cut at
  every length.

## Used by

- [The classifier of DOS programs](dos-programs.md), to find a bound
  program's stub.
- [The DOS machine](dos/machine.md), which loads its programs with it,
  and fills in their imports from Glide ([DOS Glide](dos/glide.md)).
- [Star Trek: Deep Space Nine - Harbinger](../engines/stharbinger/formats/executable.md):
  the credits' text, and `reluva-tool stharbinger exe-strings` and
  `exe-disasm`.
