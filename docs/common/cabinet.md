# Microsoft cabinets

## What it is

Microsoft's cabinet files (`.cab`, `MSCF`): files packed together into
folders of data blocks, as Windows Installer setups keep their files, a
set of cabinets spanning discs or files, one folder going on from one
cabinet into the next. `src/common/cabinet.cpp` (`reluva::CabinetSet`,
`readCabinetSet`, `CabinetReader`) reads a set and unpacks its files.
Not InstallShield's own cabinets, which are another format
([installshield.md](installshield.md)).

## What Reluva supports

- **A set** of cabinets given in order (`readCabinetSet`), each a file,
  a file on a disc's image, or bytes held in memory (`CabinetVolume::bytes`:
  a stream of a Windows Installer database, as a patch's setup keeps its
  cabinet, read out of the database whole first): their headers, folders and files, a folder
  that goes on into the next cabinet joined into one, and each file
  listed once, where it starts. Checked: each is a cabinet of version
  1.3, of one set number, at its place in the set, the name each gives
  the next the next's (in any case); and no cabinet is missing before the
  first or after the last.
- **Unpacking** (`CabinetReader`): a file's bytes handed on a block at a
  time. Files read in their folder's order unpack the folder once, never
  held whole, and a file before the last one read starts its folder
  again. Folders stored as they are, with MSZIP,
  or with LZX ([lzx.md](lzx.md)), its window from the folder's type. Every block's
  checksum is checked where it has one, and a file must end inside its
  folder. `extractCabinetFile` unpacks one small file into memory.
- **Names** are UTF-8 where the file's attributes say so (`0x80`), else
  read as Windows-1252.
- **Not read:** Quantum folders (refused when a file of one is unpacked,
  by name), a method no cabinet has (refused too), and the reserved
  bytes' meaning (passed over). A cabinet in a database's stream is read
  from memory, not in place. Nothing is written.

## The format

Numbers are little-endian.

| Offset | Size | Header |
|---|---|---|
| 0 | 4 | `MSCF` |
| 8 | 4 | The cabinet's size |
| 16 | 4 | Where the file entries start |
| 24, 25 | 1, 1 | The version: 3, 1 (1.3) |
| 26, 28 | 2, 2 | Folders, file entries |
| 30 | 2 | Flags: 1 a cabinet before, 2 one after, 4 reserved bytes |
| 32, 34 | 2, 2 | The set's number, and the cabinet's place in it from 0 |
| 36 | | With flag 4: the header's reserve (2 bytes), each folder's and each block's (a byte each), and the header's reserved bytes. With flag 1, the cabinet and disc before, and with 2 the ones after: each a name ended by a 0 |

- **A folder** (8 bytes and its reserve, after the header): where its
  first data block is in this cabinet (4), how many blocks it has here
  (2), and how it's packed (2): the method in the low 4 bits, 0 none, 1
  MSZIP, 2 Quantum, 3 LZX, the window in bits 8 to 12.
- **A file entry** (16 bytes and its name): its size (4), where it starts
  in its folder's unpacked data (4), its folder (2), date, time and
  attributes (2 each), its name ended by a 0. The folder is its index in
  this cabinet, or `FFFD` for a file that began in the cabinet before,
  `FFFE` for one going on into the next, `FFFF` for both; such a file is
  listed in each cabinet it's in. `FFFE` and `FFFF` are in this cabinet's
  last folder, `FFFD` and `FFFF` in its first, which goes on from the
  cabinet before's last.
- **A data block:** a checksum (4; 0 for none), its packed bytes (2), its
  unpacked bytes (2), its reserve, then its data. The checksum is the
  data's 32-bit words XORed, a last part of one to three bytes taken
  first byte highest, then the same over the two sizes and the reserve,
  starting from the data's.
- **A block cut at a cabinet's end** says it unpacks to 0 bytes; the rest
  of its data is the next cabinet's first block, which says how many the
  two make. Each part has its own checksum.
- **MSZIP:** each block is `CK` and a deflate stream (RFC 1951) unpacking
  to at most 32,768 bytes, which may copy from the 32 KiB unpacked before
  it in the folder, as the files below do.
- **LZX:** each block is one LZX frame of the folder's stream
  ([lzx.md](lzx.md)), unpacking to 32,768 bytes, the folder's last to
  what's left; the decoder's window and state go on from block to block
  through the folder, and start again with the next folder.

### Limits

- A folder is taken to go on into the next cabinet when a file does
  (`FFFE`, `FFFF`). A set cut between two blocks of a folder with no file
  over the cut would read as two folders, the second's offsets wrong
  *(guessed)*: no such set was seen.
- A file in the second part of a folder that goes on gives its offset
  from the folder's start in the first cabinet *(inferred; in the one set
  seen, that part holds only the file that goes on)*.

## Sources and checks

- **Where the facts come from:** Microsoft's published
  [Microsoft Cabinet Format](https://learn.microsoft.com/en-us/previous-versions/bb417343(v=msdn.10)),
  its checksum method among them, and [RFC 1951](https://www.rfc-editor.org/rfc/rfc1951)
  for deflate, inflated by `inflateMore` (`src/common/inflate.h`); LZX's
  sources are [lzx.md](lzx.md)'s. The code is Reluva's own.
- **How it was checked:** `common.unit.cabinet` reads cabinets built by the
  test (`tests/support/cabinet_writer.h`, deflating with the fixed codes):
  folders of MSZIP, LZX (by the test's own LZX encoder,
  `tests/support/lzx_writer.h`) and none, blocks of 1,000 bytes and of 32,768, a folder
  past MSZIP's 32 KiB of history, an empty file, reserved bytes, no
  checksums; LZX folders of the 2 MB window and a smaller one, with x86
  calls and blocks of each type, in one cabinet, in a set of two cut
  inside a block, and held in memory; a set of six cabinets cut inside a block, between two blocks
  of a folder, between folders and twice in one file, as files and on a
  disc's image; files read in order, alone and backwards; and refuses a
  set not whole or out of order, of two sets, a checksum wrong, a block
  that isn't MSZIP, an LZX block damaged, a window LZX hasn't, a file past
  its folder, Quantum, a method unknown, a cabinet in memory shorter than
  it says, and a cabinet that isn't one, and survives damaged copies. `common.unit.archives` imports from a
  set of two. Star Trek: Legacy's DVD's two cabinets (1,325 MSZIP folders,
  one going on from the first into the second through a cut block, 104,026
  blocks, their checksums checked) unpack to its install's 14,529
  files byte for byte. Its patches' cabinets, in their databases' streams
  (1.1's 2 LZX folders of 110 and 18 blocks, 1.2's of 110 and 27), unpack
  to the 7 and 15 files their setups install, byte for byte as the
  patched installs have them.
- **Confidence:** published, unless marked.

## Used by

- Star Trek: Legacy's import from its DVD
  ([game-files.md](../engines/stlegacy/systems/game-files.md#importing-it)),
  through `ImportPlan::cabinetSet` (`src/common/detection.h`), and its
  patches' files ([game-files.md](../engines/stlegacy/systems/game-files.md#patches)).
