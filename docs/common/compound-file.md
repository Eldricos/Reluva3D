# Compound files

## What it is

Microsoft's compound files ("structured storage", OLE 2's): a file system
of folders (storages) and files (streams) in one file, as Windows
Installer's databases (`.msi`) and old Office documents are kept.
`src/common/compound_file.cpp` (`reluva::CompoundFile`) reads one held in
memory.

## What Reluva supports

- Versions 3 (512-byte sectors) and 4 (4,096-byte ones), their FAT
  listed in the header and in DIFAT sectors, the mini stream and its FAT
  for streams under 4,096 bytes, and every storage and stream reached
  from the root's tree, with each one's storage (`entries()`, `find()`,
  `read()`).
- Names are kept as stored, in UTF-16: a Windows Installer database packs
  its own into them ([msi.md](msi.md#the-format)).
- Refused: other versions or sector sizes, a cutoff other than 4,096, a
  chain that leaves the FAT or the file, a stream whose chain is shorter
  than its size, a directory entry reached twice (a loop), one of no
  known type, or the root anywhere but first.
- Not read: the entries' class ids, times and state bits, and the
  red-black colouring of the tree, which only orders it. Nothing is
  written.
- The file is kept in memory whole, for the files it's meant for: a
  setup's database of a few megabytes.

## The format

Numbers are little-endian. Sector *n* starts at (*n* + 1) × the sector
size: the header takes the first, whole in version 4.

| Offset | Size | Header field |
|---|---|---|
| 0 | 8 | `D0 CF 11 E0 A1 B1 1A E1` |
| 26 | 2 | Version: 3 or 4 |
| 28 | 2 | `FE FF` |
| 30, 32 | 2, 2 | Sector size and mini sector size, as powers of two: 9 or 12, and 6 |
| 40 | 4 | Directory sectors (0 in version 3) |
| 44 | 4 | FAT sectors |
| 48 | 4 | The directory's first sector |
| 56 | 4 | The mini stream's cutoff: 4,096 |
| 60, 64 | 4, 4 | The mini FAT's first sector, and its count |
| 68, 72 | 4, 4 | The first DIFAT sector, and the count |
| 76 | 436 | The first 109 FAT sectors' numbers |

- **The FAT** gives each sector the next of its chain, or `FFFFFFFE` at
  its end; `FFFFFFFD` marks a FAT sector, `FFFFFFFC` a DIFAT one,
  `FFFFFFFF` a free one. A DIFAT sector lists more FAT sectors, its last
  number the next DIFAT sector.
- **The directory** is a stream of 128-byte entries: the name (UTF-16, up
  to 31 characters and a 0) and its length in bytes with the 0 (offsets 0
  and 64), the type (66: 1 storage, 2 stream, 5 the root), the left and
  right siblings and the child (68, 72, 76), the first sector (116) and
  the size (120, 8 bytes). Entry 0 is the root, whose child is the top of
  a tree of the entries in it, linked by their siblings; a storage's child
  is the same for what it holds. In version 3, the size's high half is
  ignored: some writers left it unset.
- **The mini stream** is the root's stream, in 64-byte mini sectors
  chained by the mini FAT; a stream under the cutoff is there, any other
  in sectors chained by the FAT. The root's start and size are the mini
  stream's.
- A file can end part way through its last sector, where its data does.

## Sources and checks

- **Where the facts come from:** Microsoft's published
  [\[MS-CFB\]: Compound File Binary File Format](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/).
  The code is Reluva's own.
- **How it was checked:** `common.unit.compound_file` reads files of
  both versions built by the test (`tests/support/compound_file_writer.h`):
  small and large streams, a storage and its streams, an empty stream,
  sizes with their high halves set, a file cut at its data's end, FAT
  sectors in two DIFAT sectors and a 7 MB stream that needs them; and
  refuses a loop in a chain and in the tree, a stream longer than its
  chain, a file cut short and versions not read, and survives damaged
  copies. Star Trek: Legacy's DVD's database (version 3, 63 streams, cut
  160 bytes into its last sector) reads whole.
- **Confidence:** published.

## Used by

- [Windows Installer databases](msi.md), and through them Star Trek:
  Legacy's import from its DVD
  ([game-files.md](../engines/stlegacy/systems/game-files.md#importing-it)).
