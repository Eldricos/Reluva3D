# Star Wars Battlefront: animations (`zaa_`, `zaf_`)

> **Status:** partial · **Code:** `src/engines/zero/formats/animations.cpp` · **Checked on:** English 1.0, all 41 sets · **Confidence:** confirmed unless marked

## Overview

A `zaa_` chunk is a set of animations: 422 in 41 sets, 8 of them the
soldiers' (`human_animation_...`). Each gives some bones a turn and a move
for every frame.

## Layout

`NAME`, then `BIN_`: blocks one after another, each a tag spelt backwards,
the size of its data, and the data, with no padding.

### The set (`SMNA`)

24 bytes with its tag. It ends with how many animations there are.

### An animation (`MINA`), 16 bytes

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Not known |
| 4 | 4 | 0 |
| 8 | 4 | Its name, [hashed](#hashed-names) *(inferred)* |
| 12 | 2 | How many frames |
| 14 | 2 | How many bones |

### A bone (`TNJA`), 48 bytes

The bones of the first animation come first, then the second's:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | The bone's name, hashed |
| 4 | 16 | Where its turn is in `TADA`: the four numbers of a quaternion, x, y, z, w |
| 20 | 12 | Where its move is: x, y, z |
| 32 | 12 | What to add to each number of the move, as floats |
| 44 | 4 | What to multiply them by first, a float |

A quaternion's numbers are over 2,047. Both are against the bone's parent,
as the skeleton's own places are ([models.md](models.md#a-skeleton-skel)).

### The numbers (`TADA`)

Each number over time starts with 16 bits, signed, for the first frame.
Then a byte says what the next is:

| Byte | Means |
|---|---|
| 0x80, n | The same for n more frames |
| 0x81, then 16 bits | A new number |
| Any other | Add it, signed |

A few hold for more frames than there are. The block's size is a multiple
of 4, even where the last byte isn't there.

### Hashed names

Unlike [the rest](ucfb.md#hashed-names), these are a CRC-32 of the name in
lower case, taken from the highest bit down: polynomial 0x04c11db7, starting
from and turned over by 0xffffffff. It's known as CRC-32/BZIP2
*(published)*.

### `zaf_`

A skeleton for a set *(inferred)*: its `BIN_` holds a
[chunk](ucfb.md#which-chunks-hold-chunks), with a turn, a move and a
hashed name for each bone. Not read.

## In Reluva

`readAnimations` unpacks a set, and `Animation::locals` poses a skeleton
at a frame. The Models page offers a model the animations that share most
of its bones, and plays them at 30 frames a second, which is a guess.

## Sources and checks

- **Where the facts come from:** the files. The hash was found by trying
  the usual CRCs on the skeletons' bones.
- **How it was checked:** 284 of the 296 hashed bones are named by a
  skeleton. Nearly every number over time ends where the next begins, and
  nearly all of 395,650 turns have length 1. The bones' moves are those of
  their models at rest. A clone trooper and an AT-AT were seen moving as
  they should. The unit tests are in `zero.unit.models`.

## Open questions

- Many animations' names. Those of soldiers are in
  [animation.md](../systems/animation.md).
- How fast they play, and an animation's first field.
- What `zaf_` is for.
