# VCDIFF binary differences

## What it is

The generic format for a file's differences from another (RFC 3284),
written by xdelta3 and open-vcdiff among others. A patch that ships
differences, rather than whole files, changes each file of the release
it applies to into the next release's. `src/common/vcdiff.cpp`
(`reluva::applyVcdiff`, `applyVcdiffFile`) applies one, and
`officialDeltaSource` (`content_official.h`) makes an official layer's
file with it.

## What Reluva supports

Decoding, with the default code table: ADD, RUN and COPY, every address
mode, windows that copy from the source or from the target already
made, any number of windows. xdelta3's application header is skipped
and its Adler-32 of each window's target checked. Refused: secondary
compression (xdelta3's default; `-S none` turns it off) and a delta's
own code table. Every size is checked against the caller's budget
(`VcdiffLimits`): a window's source segment, its encoding, its target,
and the whole target.

## The format

- **The header:** `D6 C3 C4 00`, then an indicator byte: secondary
  compression (1), the delta's own code table (2), and xdelta3's
  application header (4; its length and bytes).
- **Integers** are base 128, most significant digit first, the top bit
  set on every byte but the last.
- **Each window:** an indicator byte (copies from the source, 1, or
  from the target, 2; xdelta3's checksum, 4), the segment's size and
  position when there is one, the delta encoding's length, then the
  encoding: the window's target size, a byte for compressed sections
  (0 here), the lengths of the data, instructions and addresses
  sections, xdelta3's 4-byte big-endian Adler-32 when indicated, and the
  three sections.
- **Instructions** are bytes indexing a 256-entry code table, each one
  or two instructions with a size (0: the size follows in the
  instructions) and, for COPY, an address mode. ADD takes its bytes from
  the data, RUN one byte repeated; COPY copies from the segment followed
  by the target so far, byte by byte, so a copy overlapping what it
  writes repeats it.
- **Addresses** go through a cache reset with each window: mode 0 is the
  address itself, 1 its distance back from the current position, 2 to
  5 an offset from one of the four last addresses, 6 to 8 one byte
  picking an earlier address by its value modulo 768.

## Sources and checks

- **Where the facts come from:** RFC 3284, "The VCDIFF Generic
  Differencing and Compression Data Format" (2002): the header, windows,
  integers, the default code table (its section 5.6) and the address
  cache. xdelta3's header and checksum additions from what xdelta3 3.0
  writes, checked byte by byte on its output; the code is Reluva's own.
- **How it was checked:** `common.unit.vcdiff`: every instruction and
  address mode on hand-made deltas, windows from the target, sizes and
  checksums refused, a delta xdelta3 made from synthetic text, and the
  budget. By hand, xdelta3 3.0's output with `-S none` at each level,
  with small windows and without a source, applied to 3 MB of synthetic
  data gave its target exactly (`reluva-tool vcdiff`).
- **Confidence:** published, and confirmed against xdelta3's output.

## Used by

- **The content system**: an official layer's files made from the
  release below ([content-system.md](content-system.md), P4.5). No
  engine's patch uses it yet.
