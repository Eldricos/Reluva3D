# Avoid the Noid: packed files (`.XYZ`, `.XXZ`, `MDIDF.BIN`)

> **Status:** decoded · **Code:** `src/engines/noid/formats/packed.cpp` · **Checked on:** version 1.1, all 27 files and the 14 parts of `MDIDF.BIN` · **Confidence:** confirmed unless marked

## Overview

Every picture file but `PHONE.XYZ` is packed, and so is each part of the
music. The packing is PKZIP 1's implode
([explode.md](../../../common/explode.md)), behind a header of the game's
own. What's inside is pictures or music, whose pages come with phase 2 of
the [plan](../PLAN.md).

Nothing in a file says whether it's packed: the program knows for each file
it opens, and passes it on (`03be:009f`). `PHONE.XYZ`, `SOUNDS.SND` and
`LAUGH2` aren't.

## Layout

Numbers are little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Method: 6, as a zip numbers it. The program takes no other (`0a9a:00ce`) |
| 2 | 2 | Flags, as a zip entry's |
| 4 | 4 | Size packed, without this header |
| 8 | 4 | Size unpacked |
| 12 | 4 | CRC-32 of the unpacked data, as a zip's |
| 16 | | The packed data |

### Flags

Bit 1 is an 8 KB window and bit 2 a third tree (`0a50:0348`), as in a zip.
No file has either: all are of the 4 KB window and two trees. `MAN.XXZ`
alone has bit 15, which this code doesn't look at; what set it isn't known.

### The music's bank

`MDIDF.BIN` starts with how many parts it has (2 bytes; 14), then where
each starts in the file (2 bytes each). Each part has the header above.

## Behaviour

- **A wrong CRC-32** stops the program with a message naming the file, as
  does a method other than 6 (`03be:029b`) *(from the code)*.
- **A copy from before the start** gives zeros (`0a9a:0246`), as Reluva's
  does *(from the code)*.

## In Reluva

- `noid::unpack` and `noid::unpackBank`, on the shared `reluva::explode`.
- *Verify Game Files* unpacks every packed file and checks its CRC-32. The
  four with none are checked against version 1.1's own.
- `reluva-tool noid files` lists what each file holds, and
  `reluva-tool noid unpack` writes it out.

## Sources and checks

- **Where the facts come from:** the files, and the program's unpacker
  (`0a50:0000` to `0b1a:0000`), read for what it accepts. The packing itself
  is from PKWARE's published description.
- **How it was checked:** all 41 pieces unpack to their size and CRC-32.
  `noid.unit.packed` tests the reader on files made in code, and the
  `files` step of `noid.gamedata` on the game's.
