# DOS programs (MZ) and EXEPACK

## What it is

The `.EXE` files DOS runs, and Microsoft's EXEPACK, which packed many of
them so that they unpack themselves as they start. Read by
`src/common/mz.cpp` (`parseMz`, `unpackExepack`). `reluva-tool mz-info`
prints what one holds and can save its image, unpacked.

## What Reluva supports

- The image DOS loads, where it starts, its stack and its relocations.
- EXEPACK's two layouts: that image as it was before packing, with all of
  these.
- Where the program ends in its file. What follows it (an overlay, or a
  [Windows program](ne.md)) isn't read.

It's for reading a game's text and tables out of its program. Reluva
doesn't run DOS programs. Other packers (LZEXE, PKLITE) aren't known.

## The format

Numbers are little-endian words. A paragraph is 16 bytes.

### The header

| Offset | Contents |
|---|---|
| 0 | `MZ` |
| 2 | bytes in the last page; 0 if it's whole |
| 4 | pages of 512 bytes, the last one counted, with the header |
| 6 | how many relocations |
| 8 | the header's size, in paragraphs; the image follows |
| 10, 12 | paragraphs of memory it needs after the image, and the most it wants |
| 14, 16 | its stack: segment, offset |
| 18 | a checksum, usually 0 |
| 20, 22 | where it starts: offset, segment |
| 24 | where the relocations are, from the file's start |
| 26 | the overlay's number; 0 for the program |

Segments are in paragraphs from the image's start. **A relocation** is an
offset and a segment: the place of a word that holds a segment, to which
DOS adds the one it loaded the image at.

### EXEPACK

The program starts in the unpacker, whose segment begins with a table:

| Offset | Contents |
|---|---|
| 0, 2 | where the program itself starts: offset, segment |
| 4 | room for a segment as it runs |
| 6 | the unpacker's size in bytes, from this table to the relocations' end |
| 8, 10 | the program's stack: offset, segment |
| 12 | its size unpacked, in paragraphs |
| 14 | in the later layout only: the paragraphs between the packed bytes and this table, and 1 more |
| last | `RB` |

The table is 16 bytes, or 18 in the later layout, and the unpacker's code
starts right after it: the header's offset to start at is the table's size.

**The packed bytes** are everything before the table. They're read from the
last one down, and unpacked from the end of the program's memory down, in
place. First, any `0xff` bytes at the end are passed over. Then each block
is, from its end down: a command, a word (high byte first, going down) and
its data.

| Command | Meaning |
|---|---|
| `0xb0` | the next byte down, so many times |
| `0xb2` | so many bytes, as they are |
| either and 1 | the same, and it's the last block |

What's before the last block was never packed, and is already in its place.
A whole program ends there exactly, so Reluva refuses one that doesn't.

**The relocations** follow the unpacker's one message, `Packed file is
corrupt`: 16 lists, one for each 64 KB of the program, each a word for how
many and then their offsets.

## Sources and checks

- **Where the facts come from:** ModdingWiki's
  [EXE Format](https://moddingwiki.shikadi.net/wiki/EXE_Format) and
  [Microsoft EXEPACK](https://moddingwiki.shikadi.net/wiki/Microsoft_EXEPACK),
  read December 2026, which has the later layout. The earlier one, and that
  bytes before the last block are left in place, are from the unpacker in
  Wheel of Fortune's program *(confirmed)*. No code was taken from either.
- **How it was checked:** `common.unit.dos` reads programs made in the
  test: plain, in both layouts, cut short and damaged. Wheel of Fortune's
  unpacks to the same image, byte for byte, as `tools/wof-re/program.py`'s,
  which has been run. No real program of the later layout has been tried.
- **Confidence:** published unless marked.

## Used by

- No engine yet. Wheel of Fortune's will read its text, tunes and tables
  with it ([menu-exe.md](../engines/wof/formats/menu-exe.md)).
