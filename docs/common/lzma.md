# LZMA compression

## What it is

LZMA, the compression of Igor Pavlov's 7-Zip, unpacked by
`src/common/lzma.cpp` (`decompressLZMA`). Installers use it, NSIS's among
them ([nsis.md](nsis.md)).

## What Reluva supports

A stream that ends with LZMA's end mark, after five bytes that say how it
was packed: every setting of those, and any size the caller allows.

A stream whose size is given instead, with no mark, isn't read: it fails
where the mark should be. Nor are `.lzma`, `.7z` or `.xz` files, or LZMA2.
LZMA has no checksum: most damaged streams fail, but some unpack to the
wrong bytes, so what holds the stream has to check it.

## The format

The first byte is `lc + 9 * (lp + 5 * pb)`, three numbers used below; the
next four are the window's size, little-endian: how far back a match may
go, 4096 at the least. The rest is one string of bits.

**Bits.** Each is packed by how likely it is to be 0, kept as a chance out
of 2048 which starts at half and moves a 32nd of the way towards each bit
as it comes. There are chances for each kind of bit in each situation, so
they learn separately. The packed bytes start with a 0, and their
arithmetic comes out at exactly 0 after the end.

**Steps.** The output is made by steps of these kinds, told apart by up to
four bits:

| Bits | Step |
|---|---|
| 0 | a byte |
| 1 0 | a match: a length and a distance back |
| 1 1 0 0 | one byte, from the last distance |
| 1 1 0 1 | a length, from the last distance |
| 1 1 1 0 | the same, from the distance before that |
| 1 1 1 1 0, 1 1 1 1 1 | the same, from the third and the fourth |

- **A byte's** chances depend on the top `lc` bits of the byte before and
  the lowest `lp` bits of its place. After a match they depend too on the
  byte that would have gone on with it, up to the first bit that differs.
- **A length** is 2 to 273, in three ranges: 3 bits, 3 bits or 8.
- **A distance** starts with 6 bits, giving its two highest bits and how
  many are below them. From 128 up, all but the lowest four of those are
  packed as if even.
- **The end mark** is a match with the largest distance, 2^32.

Which chances a step uses also depends on what the last few steps were
(one of 12 states), and the lowest `pb` bits of the place.

## Sources and checks

- **Where the facts come from:** Igor Pavlov's
  [LZMA specification](https://www.7-zip.org/a/lzma-specification.7z)
  (draft, 14 June 2015).
- **How it was checked:** the specification's own examples; 1,500 streams
  packed by Python's `lzma` module (liblzma), with every `pb` and every
  `lc` and `lp` it makes (up to 4 together); 30,000 damaged ones, for
  staying in bounds; and Ghost Hunters Majesty Manor's installer
  ([nsis.md](nsis.md)). `common.unit.archives` unpacks two samples that
  take every kind of step, whole, cut short and damaged.
- **Confidence:** published. `lc` and `lp` over 4 together are from the
  specification alone.

## Used by

- [nsis.md](nsis.md): an installer's files and its header.
