# LZX

## What it is

LZX, Microsoft's compression of cabinets' type-3 folders: LZ77 matches in
a window of 32 KiB to 2 MiB, with Huffman codes, the stream cut into
frames of 32 KiB. `src/common/lzx.cpp` (`reluva::LzxDecoder`) unpacks it a
frame at a time; the cabinet reader ([cabinet.md](cabinet.md)) gives it a
folder's data blocks, one frame each.

## What Reluva supports

- **Windows** of 2^15 to 2^21 bytes, as a cabinet folder's type gives
  them (bits 8 to 12); others are refused.
- **Blocks** of each of the three types, verbatim, aligned offset and
  uncompressed, of any length up to 2^24 - 1 bytes, starting anywhere in
  a frame and running on across frames.
- **The x86 call translation** (E8), when the stream's header asks for
  it, over the first 32,768 frames, as published.
- **The stream goes on** from frame to frame: the window, the three
  repeated offsets, the trees' lengths and a block or a match left
  unfinished. `reset` starts a new stream, as each cabinet folder is.
- **Refused:** a frame of 0 or more than 32 KiB, a short frame that isn't
  the stream's last, a block of no type LZX has, trees that can't be
  built, a match from before the stream's start or past its block, and
  a frame whose data runs out. A damaged stream fails; it never reads
  outside its input or window.
- **Not done:** compressing. LZX as MS-PATCH uses it for delta patches
  (a reference file before the window) isn't read.

## The format

Bits are read from 16-bit little-endian words, highest bit first. The
cabinet format's and MS-PATCH's accounts agree on most of it; where
they disagree, the data settled it (below).

### The stream and its blocks

- **Header**, once at the stream's start: a bit, 1 if x86 calls are
  translated, then the translation size in 32 bits (two words, the high
  first).
- **A block's header:** its type in 3 bits (1 verbatim, 2 aligned, 3
  uncompressed), its unpacked length in 24.
- **Verbatim and aligned blocks:** an aligned block first has its
  aligned offset tree, 8 lengths of 3 bits. Then the main tree's lengths
  for the 256 literals, then for its match elements (8 per position
  slot), then the length tree's 249, each run of lengths through a
  pretree of 20 lengths of 4 bits. A pretree code of 0 to 16 is the change
  from the last block's length (0 at a stream's start), taken off it mod
  17; 17 is 4 to 19 zeros (4 bits more), 18 is 20 to 51 zeros (5 bits),
  19 is 4 or 5 (1 bit) of one length, the next code saying which.
- **Elements:** a main element below 256 is a literal. Above, its low 3
  bits are the match length less 2, 7 meaning the length tree gives the
  rest (7 + its element); the rest is the position slot. Slots 0 to 2 are
  the repeated offsets R0, R1 and R2, used (and the one used swapped to
  R0); a higher slot gives a new offset from its base and its footer bits
  (0 for slots below 4, then (slot - 2) / 2, at most 17), less 2, which
  pushes R0 and R1 down. In an aligned block a slot of 3 or more footer
  bits reads all but its last 3 as bits and those 3 by the aligned tree.
- **Uncompressed blocks:** the bits are dropped to the next word's start
  (a whole word if they're at one already), then R0, R1 and R2 as 32-bit
  numbers and the block's bytes as they are; a block of an odd length is
  followed by a byte of padding.
- **Position slots:** 2^n bytes of window take the slots up to the first
  whose base reaches 2^n: 30 for 32 KiB, 32, 34, 36, 38, 42 and 50 for
  2 MiB.
- **x86 calls:** in each frame (but its last 10 bytes), a byte E8 is
  followed by a 32-bit number. If it's from minus the call's place in the
  stream up to the translation size, it was turned into an absolute
  address, and is turned back: less the place if it isn't negative, plus
  the translation size if it is. The 4 bytes after an E8 aren't looked at
  for another.

### What the data settled

The cabinet format's page and MS-PATCH differ in places, and one point
both make the data contradicts. Each was decided by decoding Star Trek:
Legacy's two patches' cabinets (2 folders each, 265 frames in all) both
ways: only one way gives the files byte for byte as the patched installs
have them, every block's checksum good.

| Point | The cabinet format | MS-PATCH | The data |
|---|---|---|---|
| A tree length's change from the last | added, mod 17 | taken off, mod 17 | taken off: added fails in the first block |
| The aligned offset tree | after the main tree | before it | before |
| Aligned bits used from | 4 footer bits (decoding) | 3 by its encoding, 4 by its decoding | 3: 5,018 and 5,182 matches have just 3 |
| Bytes left untranslated at a frame's end | 6 | 10 | 10: 6 makes one file wrong in each patch |
| A pad byte after an odd uncompressed block | not said | yes | yes: 1.2's one uncompressed block (8,253 bytes) fails without it |
| Position slots for 2 MiB | 42 | 50 | 50: 42 fails |
| Matches across a frame's end | none | none | 103 in 1.1's cabinet, 108 in 1.2's |

The dropped bits before an uncompressed block's offsets, a whole word when
they're at a word's start already, are as both documents say; the one
such block seen isn't at a word's start, so the data doesn't confirm it
*(published)*.

## Sources and checks

- **Where the facts come from:** Microsoft's published
  [Microsoft LZX Data Compression Format](https://learn.microsoft.com/en-us/previous-versions/bb417343(v=msdn.10)#microsoft-lzx-data-compression-format)
  (in the cabinet format's page) and
  [\[MS-PATCH\]: LZX DELTA Compression and Decompression](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-patch/),
  and where they differ, the data: Star Trek: Legacy's patches' cabinets
  decoded each way, against the files of installs the patches' own setups
  patched. The code is Reluva's own.
- **How it was checked:** `common.unit.lzx` decodes streams made by the
  test's own encoder (`tests/support/lzx_writer.h`, written from the same
  documents): verbatim, aligned and uncompressed blocks, odd and even, in
  one frame and across frames; matches across frames; R0, R1 and R2 each
  used; aligned offsets; uncompressed blocks carrying their offsets, one
  after whole words; literals only, one byte, a frame and a byte over;
  every window, the small ones wrapping; x86 calls translated by two
  sizes, beside an uncompressed block, and not; and refuses frames cut
  short, empty, too long or short before the last, a block of type 7,
  garbage, and survives damaged copies. `common.unit.cabinet` reads LZX
  folders in cabinets. Star Trek: Legacy's patches' cabinets (1.1's 128
  frames, 1.2's 137) unpack to their 7 and 15 files byte for byte.
- **Confidence:** published, the points in the table settled by the data.

## Used by

- Microsoft cabinets' LZX folders ([cabinet.md](cabinet.md)): Star Trek:
  Legacy's patches ([game-files.md](../engines/stlegacy/systems/game-files.md#patches)).
