# ARC's packing methods

## What it is

Two of the ways System Enhancement Associates' ARC packed the files of an
archive, from 1985 on. Games used them for files of their own, without the
archive around them. `src/common/arc.cpp` (`reluva::unpackArc`) unpacks
them.

## What Reluva supports

Unpacking methods 4 and 8, by ARC's numbers, and its checksum (`arcCrc`).
Not `.ARC` archives themselves, nor the other methods.

## The format

### Runs

Before either method, repeated bytes were made shorter: a byte, `0x90` and
a count stand for that many of the byte in all, and `0x90` 0 for a `0x90`
itself.

### Method 4, squeezed

Huffman codes. A 16-bit count of nodes comes first, then the nodes, two
signed 16-bit numbers each: where a 0 bit leads and where a 1 does. 0 and
up is another node, and below 0 is the byte -(number + 1), 256 being the
end. The codes follow, read from each byte's lowest bit up, starting at
node 0.

### Method 8, crunched

LZW. The first byte is the longest a code gets, 12 bits. Codes are read
from the lowest bit up, 9 bits long at first, and longer by one when the
table of codes reaches the next power of 2. 0 to 255 are bytes, 256 empties
the table and goes back to 9 bits, and new codes are from 257.

Codes were written eight at a time. When their length changes, at 256 too,
the rest of the eight is there and means nothing.

### The checksum

CRC-16 of the unpacked bytes: polynomial `0xa001`, lowest bit first,
starting from 0.

## Sources and checks

- **Where the facts come from:** the unpacking in Test Drive's program,
  and published descriptions:
  [of "squashed" files](https://sunsite2.icm.edu.pl/pub/coast/msdos/archiver/sqshinfo.doc),
  packed much as crunched ones are;
  [Avery Lee's article](https://www.virtualdub.org/blog2/entry_345.html);
  and [Wikipedia](https://en.wikipedia.org/wiki/ARC_(file_format)). The
  code is Reluva's own, and none of ARC's or another unpacker's was read.
- **How it was checked:** `common.unit.dos_files` unpacks what the test
  packed by each method, and refuses it damaged and cut short. Test Drive's
  17 crunched files and its squeezed one come out with the size and the
  checksum each states *(confirmed)*.
- **Confidence:** published unless marked.

## Used by

- **`testdrive`**: every picture file
  ([pes.md](../engines/testdrive/formats/pes.md)).
