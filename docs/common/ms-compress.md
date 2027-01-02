# COMPRESS.EXE's files (SZDD and KWAJ)

## What it is

Single files packed by Microsoft's `COMPRESS.EXE` for setup disks of
MS-DOS's and Windows 3.1's time, the last letter of their names replaced:
`SETUP.EX_`, `README.TX$`. `EXPAND.EXE` and Windows' `LZEXPAND.DLL` unpack
them. `src/common/ms_compress.cpp` (`reluva::expandFile`) does so here.

## What Reluva supports

Unpacking all three kinds there are, and the files' names from before
(`expandedName`), kept in lower case where the packed one's is. No game's
import uses it yet. `reluva-tool expand` unpacks a file by hand.

## The format

Numbers are little-endian.

| Kind | Header |
|---|---|
| SZDD | `SZDD` `88 F0 27 33`, `A`, the name's missing letter (0: not known), the unpacked size (32 bits) |
| SZDD, QuickBASIC 4.5's | `SZ` `20 88 F0 27 33 D1`, the unpacked size (32 bits) |
| KWAJ | `KWAJ` `88 F0 27 D1`, the method, where the data starts, flags (16 bits each), and what the flags say |

**KWAJ's flags**, each followed by its part in this order: 1, the unpacked
size (32 bits); 2, two bytes; 4, a 16-bit length and that many bytes; 8,
the name; 16, its ending (both text ended by a 0, of at most 8 and 3
letters); 32, a 16-bit length and a text. What 2 and 4 hold isn't known.

**SZDD's data** is LZSS over a window of 4,096 bytes, all spaces at first.
A byte of flags, lowest first, says of each of the next eight items whether
it's a byte (1) or a copy (0). A copy is two bytes: the window's place
(the first byte, and the second's high four bits above it) and the length
less 3. The first byte unpacked goes at 4,096 - 16; in QuickBASIC's kind,
at 4,096 - 18.

**KWAJ's methods:**

| Method | Data |
|---|---|
| 0 | As it is |
| 1 | Every bit inverted |
| 2 | As in QuickBASIC's SZDD |
| 3 | LZ and Huffman codes, below |
| 4 | Blocks of deflate data |

**Method 3** reads bits from each byte's highest down. Six 4-bit numbers
say how five lists of code lengths are kept (the sixth isn't used); the
lists follow; and then the data. The codes are canonical, for: copies (16),
copies just after a run (16), runs (32), a distance's high six bits (64)
and bytes (256). A list is all one length, enough for its number of codes
(0); steps, a 0 bit for the same as before, `10` for one more, `11` and
four bits for any (1); two bits for one less, the same, one more, or 3 and
four bits for any (2); or four bits each (3). Ways 1 and 2 start with four
bits for the first.

The data starts with a copies code. Not 0, it's a copy of that and 2 bytes,
its distance back a code and six bits; the next is a copies code. 0 is a
run: a code, and one more than that many bytes; then comes a copies code if
it was the longest (32), or else one of those for after a run. The window
starts as spaces.

**Method 4's** blocks are each a 16-bit length, `CK`, and a deflate stream
of up to 32 KB that may copy from the blocks before. A length of 0 ends
them.

## Limits

A KWAJ file without its size, packed by method 3, ends where its bits do:
what's left of the last byte could be taken for another item *(guessed)*.

## Sources and checks

- **Where the facts come from:** Stuart Caie's
  [description of both formats](https://www.cabextract.org.uk/libmspack/doc/szdd_kwaj_format.html).
  The code is Reluva's own, and none of libmspack's was read.
- **How it was checked:** `common.unit.old_documents` unpacks a file of
  each kind and method, made in the test, and refuses them cut short. By
  hand, six files packed by the `mscompress` program (37 bytes to 3 MB)
  came out as they went in, and so did libmspack's KWAJ sample of method 3,
  by eye, and its damaged ones were refused. No setup disk's own file has
  been tried, nor one of method 4 that another program made.
- **Confidence:** published unless marked.

## Used by

- No game yet: `reluva-tool expand` only.
- `src/common/install_archive.cpp`: every import, as one of the kinds
  of [install-archives.md](install-archives.md).
