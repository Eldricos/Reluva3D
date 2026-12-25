# LZEXE's packed programs

## What it is

DOS programs packed by Fabrice Bellard's LZEXE, as many games of the early
1990s were: the program compressed, with a short unpacker that runs first.
What a game keeps in its program (text, tables, sounds, an index to its
other files) can't be read until it's unpacked. `src/common/lzexe.cpp`
(`reluva::unpackLzexe`) does so without running it.

## What Reluva supports

- **Version 0.91,** told by `LZ91` in the header: the program as it's
  loaded, where its relocations are, and its first registers.
- **Writing it out again** as a plain MZ program (`writeDosProgram`), for a
  disassembler. `reluva-tool unlzexe` does this by hand.
- **Not other versions.** No program packed by one has been at hand.
- What follows the program in its file (an overlay) isn't read.

## The format

Numbers are little-endian; a paragraph is 16 bytes.

**The file** is an MZ program without relocations. Its header is two
paragraphs, with `LZ91` at `0x1c`. The compressed program follows, from the
start of the first segment, and then the unpacker, in the segment that
execution starts in:

| Offset in that segment | Size | What |
|---|---|---|
| `0x00` | 2, 2 | the program's IP and CS |
| `0x04` | 2, 2 | its SP and SS |
| `0x08` | 2 | the compressed program's size, in paragraphs: it ends where this segment starts |
| `0x0a` | 2 | how many paragraphs the unpacker moves itself up by before it unpacks |
| `0x0c` | 2 | this segment's size, in bytes |
| `0x0e` | | the unpacker's code |
| `0x158` | | the relocations |

CS and SS are counted from the start of the program. The unpacked program
is never longer than the compressed size and the move together, as it
would then run into the unpacker.

**The compressed program** is bytes, and among them words of 16 bits that
say what each is, used from the lowest bit. A new word is taken from the
bytes as soon as the last one's sixteenth bit is used, not when the next
bit is needed.

| Bits | Bytes | What |
|---|---|---|
| `1` | one | that byte |
| `0 0 a b` | one, `d` | a copy of 2 + `ab` bytes, from 256 - `d` back |
| `0 1` | two, `l` and `h` | a copy of 2 + (`h` & 7) bytes, from 8,192 - ((`h` >> 3) << 8 \| `l`) back |
| `0 1`, with `h` & 7 zero | three, the last `n` | `n` of 0 ends the program; 1 does nothing here (the unpacker moves its segments on); else a copy of `n` + 1 bytes from as far back |

A copy may overlap what it makes, a byte at a time.

**The relocations** are the distances between the words to change, from the
start of the program: a byte each, or a 0 and then a word. A word of 0
moves on by 0xfff paragraphs without a relocation, and one of 1 ends the
list.

**In Reluva,** the memory that an unpacked program asks for past its image
is worked out to be as much in all as the packed one asks for.

## Sources and checks

- **Where the facts come from:** the unpacker itself, disassembled in
  `KEEN1.EXE` (Commander Keen 1, 1.31) with `ndisasm`: the moves at
  `0x0e` and `0x2b`, the unpacking at `0x5b` and the relocations at `0xfc`
  of its segment. Its 330 bytes of code are the
  same in the six other programs looked at.
- **How it was checked:** the five Commander Keen games' programs and two
  of their publisher's hint readers were unpacked by this code and by a
  separate script, and came out the same. Episodes 4 and 5 come to the
  sizes [published](https://moddingwiki.shikadi.net/wiki/Commander_Keen_4-6)
  for them unpacked. Episodes 3 and 5 were compared with the running
  program's memory in DOSBox: over nine tenths is the same, the rest being
  what a program changes as it runs. `common.unit.lzexe` packs programs with
  every kind of item, and refuses them cut short and damaged.
- **Confidence:** from the code unless marked; the layout confirmed on
  those seven programs.

## Used by

- **`keen`**: its programs hold text, tables and sounds
  ([files.md](../engines/keen/formats/files.md#in-the-programs)).
