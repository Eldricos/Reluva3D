# Microsoft cabinets (.cab)

## What it is

Microsoft's archives from 1996 on, which begin with `MSCF`: setup
programs and patches carry their files in them. They aren't
[InstallShield's](installshield.md), which have the same ending.

## What Reluva supports

`common/ms_cabinet.cpp` (`unpackCabinet`) unpacks a whole cabinet in
memory and checks its checksums. Its folders may be stored or packed by
MSZIP. Quantum, LZX and sets that go on from one cabinet to another are
refused.

## The format

Numbers are little-endian.

| Part | Fields |
|---|---|
| Header, 36 bytes | `MSCF`; the cabinet's size (at 8); where the files' records are (16); its version (24); how many folders (26) and files (28), flags (30), the set's id and its place in it (16 bits each) |
| With flag 4 | Three sizes of the maker's own bytes: here (16 bits), in each folder's record, in each block (a byte each); then those here |
| A folder, 8 bytes | Where its first block is (32 bits), how many blocks, how it's packed (16 each: 0 stored, 1 MSZIP, 2 Quantum, 3 LZX in the low four bits) |
| A file, 16 bytes | Its size, where it starts in its folder (32 bits each); its folder's number, date, time and attributes (16 each); then its path, ended by a 0, with `\\` between folders |
| A block, 8 bytes | Its checksum (32 bits), its size packed and unpacked (16 each); then its data |

Flags 1 and 2 say that it goes on from another cabinet, or in another.

A folder is one stream cut into blocks of up to 32 KB unpacked, and its
files are parts of it, one after another. An MSZIP block is `CK` and a
deflate stream, which may copy from the blocks before it.

**The checksum** is 0 for none. It takes the data as 32-bit numbers, one
XOR the other; up to three bytes left at the end make one number, the
first highest. The block's two sizes, and the maker's bytes after them, are
then added the same way.

## Sources and checks

- **Where the facts come from:** Microsoft's published description,
  [\[MS-CAB\]](https://learn.microsoft.com/en-us/openspecs/exchange_server_protocols/ms-cab/).
- **How it was checked:** the cabinet in Force Commander's 1.1 update (13
  files, 506 blocks) gives the same bytes for its three large files as the
  `cabextract` program, and every checksum in it is right.
  `common.unit.old_documents` tries made-up ones, stored and packed, cut
  short and damaged.
- **Confidence:** published.

## Used by

- **`gamepp`**: Force Commander's 1.1 update
  ([update.md](../engines/gamepp/formats/update.md)).
