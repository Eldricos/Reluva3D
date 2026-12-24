# X-Wing Alliance: flight's pictures (`.DAT`)

> **Status:** decoded · **Code:** `src/engines/xwing/formats/pictures.cpp` · **Checked on:** English 1.0, all 38 files (3,322 pictures) · **Confidence:** confirmed unless marked

## Overview

The files of `RESDATA/`: planets and backdrops, explosions, the cockpit's
displays, flight's letters. A file holds groups of pictures, and a
picture is known by its group and its number in it.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `0x57062357` |
| 4 | 4 | `0x56022356` |
| 8 | 2 | 1 |
| 10 | 2 | How many groups |
| 12 | 2 | How many pictures in all |
| 14 | 4 | How long the pictures are, in bytes |
| 18 | 4 | Not known |
| 22 | 8 | 0 |
| 30 | 4 | How long the groups' table is: 24 bytes a group |
| 34 | | The groups' table, then the pictures |

### A group

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Its number |
| 2 | 2 | How many pictures |
| 4 | 4 | How long its pictures are, in bytes |
| 8 | 4 | How many colours they have in all |
| 12 | 8 | 0 |
| 20 | 4 | Where its pictures start, from the end of the table |

### A picture

A header of 18 bytes, a second of 44, the colours and the pixels:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | How the pixels are stored: 7, 23 or 24 |
| 2 | 2 | Width |
| 4 | 2 | Height |
| 6 | 4 | 0 |
| 10 | 2 | Its group's number |
| 12 | 2 | Its number |
| 14 | 4 | How long the rest of it is, in bytes |
| 18 | 4 | The same length |
| 22 | 4 | 44: this header's length |
| 26 | 4 | Where the pixels are, from offset 18 |
| 30 | 4 | The same length again |
| 34 | 8 | Width and height again |
| 42 | 8 | An offset, across and down: where it's drawn from its place *(inferred)* |
| 50 | 4 | How the pixels are stored, again |
| 54 | 4 | 24 |
| 58 | 4 | How many colours |
| 62 | | The colours: red, green and blue, a byte each |

### Pixels

| Kind | Pictures | Pixels |
|---|---|---|
| 7 | 1,732 | Rows of codes: how many codes (1 byte), then each; from `0x80`, `code - 0x80` clear pixels, else that many indices follow |
| 23 | 828 | The same, but from `0xc0`, `code - 0xc0` clear pixels, and from `0x80`, `code - 0x80` pairs of an opacity and an index |
| 24 | 762 | A pair for each pixel, an index and its opacity |

Kinds 7 and 23 end with a zero byte. A clear pixel of kind 24 can have
an index past the colours.

## In Reluva

`parseDat` (`src/engines/xwing/formats/pictures.h`) reads a file's
pictures. The data viewer's Resources page shows a group at a time.
`reluva-tool xwing formats <install> -only .dat` reads them all.

## Sources and checks

- **Where the facts come from:** the files compared.
- **How it was checked:** all 38 read, every picture filling its length
  and every group its own; pictures looked at in the viewer.
  `xwing.unit.formats` reads a picture of each kind made in the test.

## Open questions

- The 4 bytes at 18 of the header.
