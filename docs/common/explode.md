# PKZIP 1's "implode" compression

## What it is

A compression of PKZIP 1's (zip's method 6), from before deflate. It's in
old `.zip` files, and in game files packed the same way.
`src/common/explode.cpp` (`reluva::explode`) unpacks it. It isn't the
[PKWARE DCL's](dcl.md), which is called "implode" too.

## What Reluva supports

Unpacking all four kinds there are, and zip entries packed this way
(`src/common/zip.cpp`). The size unpacked has to be known: the data doesn't
mark its end.

**Not supported:** some archives of PKZIP 1.01 and 1.02. By a published
write-up, those took the shortest copy from the window's size instead of
from the trees. Such an entry fails its CRC-32 and is reported, not
unpacked wrongly.

## The format

Two things aren't in the data itself. A zip entry's flags say them.

| Zip's flag | Clear | Set |
|---|---|---|
| Bit 1 | Copies reach back 4 KB: 6 low bits | 8 KB: 7 low bits |
| Bit 2 | Two trees; a literal is 8 bits as they are; the shortest copy is 2 bytes | Three trees; literals are coded; the shortest copy is 3 bytes |

- **The trees** come first: literals' (256 symbols) if there is one,
  lengths' (64), distances' (64). Each is a byte with how many bytes
  follow, less one. In each of those, the low four bits are a code's
  length less one, and the high four how many symbols in a row have it,
  less one.
- **The codes** aren't stored. Symbols are put in order by length, then
  value. The last gets the code of all zeros, and the codes count up from
  there to the first.
- **Then bits,** each byte's lowest first. Codes are read from their
  highest bit.
  - A 1 bit, then a literal.
  - A 0 bit, then a copy: the distance's low bits, the distance's code
    (its high six bits), and the length's code. A length of 63 has 8 bits
    more to add. The distance is one more than stored, and the length more
    by the shortest copy.
- **Before the start,** a copy finds zeros.

## Sources and checks

- **Where the facts come from:** PKWARE's published `APPNOTE.TXT`,
  sections 4.4.4 and 5.3. Hans Wennborg's article on zip's old methods
  (<https://www.hanshq.net/zip2.html>), read for facts only, has the zeros
  before the start and PKZIP 1.01's difference. The code is Reluva's own.
- **How it was checked:** `common.unit.archives` (`explode`) unpacks each
  kind, made by a small packer of the tests' own, and rejects damaged data.
  Info-ZIP's `unzip` 6.00 reads that packer's data the same, for each kind.
  Avoid the Noid's 41 packed pieces unpack to the sizes and CRC-32s they
  come with, here and in `unzip`. They are all of one kind: 4 KB, two trees.
- **Confidence:** confirmed, except the note on PKZIP 1.01, which is
  published.

## Used by

- **`noid`**: Avoid the Noid's pictures and music
  ([packed.md](../engines/noid/formats/packed.md)).
- Any engine that reads `.zip` files.
