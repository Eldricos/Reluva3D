# Wheel of Fortune 2003: sequences (Chunky)

> **Status:** partial · **Code:** none yet · **Checked on:** the English release's 1,220 sequences, in `wheel.dat` and `menus.dat` · **Confidence:** from the code unless marked

## Overview

Type 12 in the [data archives](dat.md), `LE_DATA_Chunky`: 940 in
`wheel.dat`, 280 in `menus.dat`. They are the game's animations: each
puts sprites from its own archive on the screen frame by frame, and
starts sounds, over time. The game runs them itself; Reluva hosts it, so
it doesn't need to read them.

## Layout

### Chunks

A sequence is a tree of chunks, each starting with a 4-byte word:

| Bits | Field |
|---|---|
| 0–23 | The chunk's length, these 4 bytes included |
| 24–31 | Its id |

The program reads them through a reader of its own, up to 7 chunks deep
(0x453ed0 enters the next chunk and gives its id, 0x454030 leaves it,
0x4540d0 reads from it). In all 1,220 sequences the top chunk is id 1
and spans the whole entry.

The program's names for the ids are a table at 0x46aeb0:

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

This game's use only ids 1, 3, 5, 0x14, 0x81 and 0x88 *(seen, not traced)*.

### A sequence's chunk

Ids 1 to 0x0b are a sequence's parts. Each has a body of a fixed length
for its id, from a table at 0x46ad98, then its children, chunks to the
end of its length:

| Id | Fixed body |
|---|---|
| 1, grouping | 12 bytes |
| 2, 3, 5, 8, 9 | 16 |
| 4 | 24 |
| 6 | 23 |
| 7 | 21 |
| 0x0a | 13 |
| 0x0b | 58 |

Every sequence of the game parses so to its end *(confirmed)*. The
first 12 bytes are the same for all, read at 0x431e75 and kept in the
part's record (0x43211e on):

| Offset | Size | Field |
|---|---|---|
| 0 | 3 | When it starts, from its grouping's start: signed |
| 3 | 1 | Its layer: kept at the record's 0x5c. In a grouping its bitmaps take 1 to 16, one frame's each a different one *(seen, not traced)*; drawn in that order *(guessed)* |
| 4 | 3 | How long it lasts, signed; 0 means for good (1234567890 kept) |
| 7 | 1 | Flags: the low 6 bits kept at 0x5f, bits 6 and 7 two flags of the record's 0x6c. 4 in groupings, 0x44 in bitmaps and sounds *(seen, not traced)* |
| 8 | 4 | Bits 0 to 2 kept at the record's 0x60, bits 3 and 4 two flags: 2 in most groupings and in a grouping's last bitmap, 1 in the rest *(seen, not traced)* |

Bitmaps and sounds add 4 bytes: the entry they show or play, in the
sequence's own archive (its number there, the archive's left out): a UAP
sprite for a bitmap, in all 23,641, and a Wave for a sound, in all 721
*(seen, not traced)*.

The times are in units of the game's own: the frames of the sequences
seen are 4 apart and last 4 *(seen, not traced)*; what a unit is isn't traced.

### Other chunks

| Id | In | Body |
|---|---|---|
| 0x14, FILE_NAME_1 | the top grouping | A NUL-ended name: a `.tmp` file, `seq\doneidle.tmp`, the one the sequence was made from *(inferred)* |
| 0x88 | groupings and bitmaps | Four signed 32-bit numbers: left, top, right and bottom on the 800 × 600 screen. A bitmap's is where its sprite goes, its width and height the sprite's, in place of the sprite's own X and Y *(seen, not traced)* |
| 0x81 | sounds | 1 byte, 0 in all *(seen, not traced)* |

### How the game plays one

Each time a sequence is run (0x431c00) it walks its grouping's children
from where it last stopped, and for each part whose start has come,
after the last one started, makes and starts the part (0x431d50): a
bitmap's sprite, a sound's wave. A grouping's own fixed body is for its
own place in the one around it.

## In Reluva

Not read: the game, hosted, plays them itself. The data viewer doesn't
list them.

## Sources and checks

- **Where the facts come from:** the program's chunk reader (0x453ed0
  to 0x454180), its sequence parts' reader (0x431c00, 0x431d50) and
  their lengths (0x46ad98), its names (0x46aeb0); the sequences for the
  values seen.
- **How it was checked:** every sequence of the two archives walked by
  those lengths, to its end, with a script of the moment (not kept);
  each bitmap's and sound's entry looked up in its archive: a sprite or
  a wave, every one. `seq\mapikcnt.tmp` read through: a stack of
  layers, frames every 4 units over 76.

## Open questions

- What a time unit is, and what the flags in bytes 7 and 8 do.
- The other ids' fixed bodies, which this game has none of.
