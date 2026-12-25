# LZEXE

## What it is

A packer for DOS programs, by Fabrice Bellard (1989 and 1990): an `.EXE` that
unpacks itself as it starts. `src/common/lzexe.cpp`
(`reluva::unpackLzexe`) unpacks one without running it.

## What Reluva supports

Version 0.91's files, marked `LZ91`. Not 0.90's (`LZ09`), nor the places in
the program that DOS changes as it loads it (relocations), which only running
it needs.

## The format

Numbers are little-endian, and a paragraph is 16 bytes.

- **The header** is a DOS program's, with `LZ91` at byte 28. The segment it
  starts in (the word at 22, in paragraphs after the header) is LZEXE's own
  code.
- **That segment** begins with eight words: where the program itself starts
  and its stack, then, at byte 8, how many paragraphs of packed data there
  are. The data ends where the segment begins.
- **The packed data** is bits and bytes in one stream. The bits come from
  words, the lowest first. A new word is read, from where the bytes have
  got to, as soon as the last bit of the one before is used.

| Bits | Then | What it means |
|---|---|---|
| `1` | A byte | That byte |
| `00` | Two bits, the high one first, and a byte | A copy of 2 to 5 bytes, from 256 minus the byte back |
| `01` | Two bytes | A copy: the second's low 3 bits and 2 are its length; from 8,192 back, less the first byte and the second's high 5 bits above it |
| `01`, with those 3 bits 0 | A third byte | 0 is the end; 1 is for the unpacker alone; else a copy of the byte and 1 |

## Sources and checks

- **Where the facts come from:** Cosmodoc's
  [LZEXE](https://cosmodoc.org/topics/lzexe/) article.
- **How it was checked:** `common.unit.lzexe` unpacks data made there and
  rejects what's damaged. All the programs of the four releases of
  Paganitzu at hand unpack to their end, with their texts whole.
- **Confidence:** published unless marked.

## Used by

- **`paganitzu`**: the few
  [texts that are in the programs of Parts 1 and 2](../engines/paganitzu/formats/programs.md).
