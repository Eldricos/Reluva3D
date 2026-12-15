# Wheel of Fortune 2003: sequences (Chunky), a first look

> **Status:** unknown · **Code:** none yet · **Checked on:** the English release's 1,220 sequences, in `wheel.dat` and `menus.dat` · **Confidence:** seen, not traced unless marked

## Overview

Type 12 in the [data archives](dat.md), `LE_DATA_Chunky`: 940 in
`wheel.dat`, 280 in `menus.dat`. They seem to be the game's animations,
putting sprites and sounds on the screen over time; this page has only
how they're framed, for Phase 4 to go on with.

## Layout

### Chunks

A sequence is a tree of chunks, each starting with a 4-byte word:

| Bits | Field |
|---|---|
| 0–23 | The chunk's length, these 4 bytes included |
| 24–31 | Its id |

In all 1,220 sequences the top chunk is id 1 and spans the whole entry.

The program's names for the ids are a table at 0x46aeb0 *(from the
code)*:

| Id | Name |
|---|---|
| 0 | NULL_STANDARD |
| 1 | SEQ_GROUPING |
| 2 | SEQ_INDIRECT |
| 3 | SEQ_2DBITMAP |
| 4 | SEQ_3DMODEL |
| 5 | SEQ_SOUND |
| 6 | SEQ_VIDEO |
| 7 | SEQ_CAMERA |
| 8 | SEQ_PRELOADER |
| 9 | SEQ_3DMESH |
| 0x0a | SEQ_TWEEKER |
| 0x0b | SEQ_LIGHT |
| 0x14–0x18 | FILE_NAME_1 to 5 |
| 0x1e–0x22 | USER_NAME_1 to 5 |
| 0x28 | DOPE_DATA |
| 0x32 | ANNOTATION |
| 0x33 | AUTHOR |
| 0x3b | COPYRIGHT |
| 0x3c | ATTRIBUTE_ARRAY |
| 0x3d | ATTRIBUTE_LIST |
| 0x80 | NULL_IN_CONTEXT: ids from here on mean something that depends on the chunk they're in |

### A grouping

Most of the top groupings seen start the same way: 12 bytes after the
chunk's word (0, a word whose top byte is 4, then 2), then a FILE_NAME_1
chunk with a name such as `seq\doneidle.tmp` (every sequence names a
`.tmp` file), then a chunk 0x88 of four 32-bit numbers, a rectangle on
the screen (335, 392, 468, 479 in `seq\doneidle.tmp`), then the
groupings' children: SEQ_2DBITMAP chunks and others.

What comes after each id's word differs from id to id; it isn't
worked out yet.

## In Reluva

Not read yet. The data viewer doesn't list them.

## Sources and checks

- **Where the facts come from:** the program's names (0x46aeb0); the
  sequences for the framing.
- **How it was checked:** every sequence's top chunk read: its id and
  length.

## Open questions

- What follows each id's word, and so the tree below the top.
- How the program plays them: timing, and what names the sprites and
  sounds they show.
