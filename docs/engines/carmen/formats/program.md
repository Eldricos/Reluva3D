# Carmen Sandiego: the program (`CARMEN.EXE`)

> **Status:** partial · **Code:** none yet · **Checked on:** version 1.1 (119,257 bytes, MD5 `7a9c0d1ad2785a5ae860d84e33b53cff`) · **Confidence:** confirmed unless marked

## Overview

Besides its code, the program holds part of the game's data: about 175
texts, its tables and its font. Reluva has to read them from the player's
own copy, at places that are right for this version only.

## Layout

### The packed file

A DOS program (`MZ`) packed with Microsoft's EXEPACK: its code starts by
unpacking the rest in memory. Unpacked, it's 118,288 bytes, with 1,798
relocations.

EXEPACK's own header is at the program's packed entry point, ending in the
letters `RB`. It has the real entry point (138d:03ec) and stack
(1e57:1000), and how much to unpack. The packed data is read backwards from
its end, as blocks: a command byte, a `u16` length, and either a byte to
repeat (0xb0) or that many bytes to copy (0xb2). A command with its lowest
bit set is the last. The relocations follow the unpacking code, as 16
lists, one for each 64 KB, of a `u16` count and `u16` offsets.

### The unpacked program

Real mode code, from Microsoft's C, with no overlays. Addresses in these
pages are segment:offset in the unpacked program, with its start at segment
0. Its data segment (DS) is 17d6. The modules, by segment, and what each
does *(from the code)*, are in
[REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-programs-modules).

### The texts

About 175 strings, 8.5 KB, in the data segment: what the staff say, the
letters, messages during a case, labels and errors. Each ends in 0 and is
written out in full. Some have C's `%s` and `%d` in them, for a name or a
number.

### The font

In the data segment, at DS:3aea:

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | the first character: 0x1f |
| 1 | 1 | the last: 0x87 |
| 2 | 2 | 7: a capital's height *(inferred)* |
| 4 | 2 | 2: the depth below the line *(inferred)* |
| 6 | 4 | two `u16` of 1: spacing *(inferred)* |
| 10 | 2 each | where each of the 105 characters is, from the font's start |

A character:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | height, in rows from the top; 0 for a space |
| 2 | 2 | width |
| 4 | 2 | 0, 1, 2 or 5: the space after it *(inferred)* |
| 6 | | the rows, one bit a pixel, highest bit first, each a whole number of bytes |

Characters 0x7f to 0x87 are drawings, such as an arrow, and not letters
*(inferred)*.

## In Reluva

Not read yet: phase 2 of the [plan](../PLAN.md), with the reader of packed
DOS programs in the shared code.

## Sources and checks

- **Where the facts come from:** the file, its unpacking code read and
  followed, and its unpacked data.
- **How it was checked:** a prototype unpacked it to the size its header
  gives, and the result disassembles as whole functions. All 105
  characters fill the font's bytes exactly, and those looked at are the
  right letters.

## Open questions

- Whether the game has other fonts: some screens' lettering may be
  pictures.
- The program's tables, each as its part of the game is worked out.
