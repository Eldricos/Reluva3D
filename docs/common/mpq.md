# MPQ archives

## What it is

Blizzard Entertainment's archive format, of 1996 on. `src/common/mpq.cpp`
(`reluva::MpqArchive`) reads one, a file of its own or put after a program;
`src/common/mpq_sound.cpp` has the two packings it keeps sounds in.

## What Reluva supports

- Reading the format's first version (0), with names in several languages.
- Files stored, encrypted, packed by [PKWARE's method](dcl.md), or packed
  as sounds: ADPCM, mono or stereo, alone or under Huffman coding with
  starting weights 6, 7 or 8.

Not read, and said to be so: later versions; files in one piece rather than
sectors, with checksums or as patches; sectors packed by zlib, bzip2 or
other methods; Huffman coding's other starting weights. Nothing writes
archives.

## The format

Numbers are little-endian.

### The header

At the start of the file, or after a program, on a multiple of 512 bytes.
Places are counted from it.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `MPQ` and 0x1a |
| 4 | 4 | The header's size: 32 |
| 8 | 4 | The archive's size |
| 12 | 2 | The version: 0 |
| 14 | 2 | The sectors' size: 512 shifted left by this |
| 16 | 4 | Where the table of names is |
| 20 | 4 | Where the table of files is |
| 24 | 4 | Records in the table of names |
| 28 | 4 | Records in the table of files |

### Hashes and encryption

Both use 1,280 fixed numbers, five tables of 256, which a short random
sequence makes. A name is hashed in capitals, with `\` between folders, in
four ways: for its place in the table of names, twice to be told from
others, and as a key. Encryption works on whole 32-bit words; bytes left
over at the end are as they were.

### The table of names

Encrypted, with the key of `(hash table)`. 16 bytes a record: the name's
two hashes, its language (a Windows number, 0 for any) in 2 bytes, 2 bytes
unused, and its record in the table of files (0xffffffff: never used). A
name's own place is its hash and (bitwise) the number of records less one,
and it's looked for from there onwards, up to a record never used. The
number is a power of two but for some players' maps: one that comes with
Brood War has 1,000 records, its files where that rule puts them.

A name can be there once for each language. Reluva takes the one asked for,
else the neutral one *(inferred)*.

**No names are kept.** Most archives have a list of some, in a file named
`(listfile)`; the rest have to be known.

### The table of files

Encrypted, with the key of `(block table)`. 16 bytes a record: where the
file is, its size packed and unpacked, and flags:

| Flag | Meaning |
|---|---|
| 0x100 | Packed by PKWARE's method |
| 0x200 | Packed, each sector's first byte saying how |
| 0x10000 | Encrypted, with the key of its name without the folder |
| 0x20000 | The key has the file's place added, then is XORed with its size |
| 0x80000000 | There is a file |

### A file

It's in sectors. A packed one starts with where each sector starts, and the
last one ends, counted from the file; encrypted with the key less one. Each
sector is encrypted with the key plus its number. One that packing didn't
make smaller is stored as it is, without a first byte.

The first byte, for 0x200: 0x08 for PKWARE's method, 0x40 for mono ADPCM,
0x80 for stereo, and 0x01 with either for Huffman coding over it.

### The Huffman coding

A byte that names the starting weights, then bits from the lowest of each
byte. The tree changes as it's read:

- **It starts** from the bytes with a weight in a fixed table, and two
  values with weight 1: the end (0x100) and a new byte (0x101). Nodes are
  kept in a list from the heaviest to the lightest; the two lightest get a
  parent until there's one tree. A 0 bit goes to the lighter child.
- **A new byte** follows its value in 8 bits. The lightest leaf becomes the
  parent of itself and the new byte's leaf, whose weight is then counted up
  by two.
- **Counting a weight up** goes on to every node above. A node that's now
  heavier than ones before it in the list changes places with the first of
  them, there and in the tree.

Starting weights 6, 7 and 8 have only the ADPCM codes, for steps of 4, 5
and 6 bits.

### The ADPCM

A byte that isn't used, a shift, and the first sample of each channel; then
a byte for each sample, the channels in turn. Steps are the IMA standard's,
and start from number 44.

| Code | Meaning |
|---|---|
| 0x00-0x7f | The sample changes by the step shifted right by the header's shift, plus the step shifted right by each of the bits 0 to 5 that's set; downwards with bit 6. The low five bits change the step |
| 0x80 | The last sample again, and the step before |
| 0x81 | 8 steps up; no sample, and the same channel is next |
| 0x82 | 8 steps down, likewise |

## Sources and checks

- **Where the facts come from:** the archive's layout from Justin
  Olbrantz's "The MoPaQ File Format". The Huffman coding, its weights and
  the ADPCM were read in the `storm.dll` of StarCraft's 1.05 patch (MD5
  `4181d56837585d1e4027073929975368`): the unpacking at 0x15008220, the
  tree at 0x15006a50, 0x15006d10 and 0x150068b0, the weights at 0x1502a638,
  the ADPCM at 0x15007ae0.
- **How it was checked:** every named file of StarCraft's three archives
  and 69 maps was read. Each of their 102,261 packed sectors was also
  unpacked by `storm.dll`'s own code, run alone: the bytes are the same.
  `common.unit.mpq` reads archives made in code, whole and damaged.
  Brood War's archives and 132 more maps were read too, but not compared.
- **Confidence:** confirmed unless marked.

## Used by

- **`starcraft`**: the game's archives and its maps
  ([files.md](../engines/starcraft/formats/files.md)).
