# Director: the score (`VWSC`, `VWLB`, `SCVW`)

> **Status:** partial · **Code:** none yet · **Checked on:** Battlegammon's 4 movies and 101 film loops (Director 6) · **Confidence:** layout confirmed; meanings inferred unless marked

## Overview

The score says what is in each channel in each frame. A movie has one, in
the chunk `VWSC`, with its frames' labels in `VWLB`. A film loop is one
too, in `SCVW`, in the same form. All numbers are big-endian.

## Layout

### Items

The chunk is a list of items: the frames in the first, then what is
attached to them.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | the chunk's size |
| 4 | 4 | -3 |
| 8 | 4 | where the count is: 12 |
| 12 | 4 | how many items |
| 16 | 4 | how many offsets the table has, the items and one more at least |
| 20 | 4 | the size of all the items together |
| 24 | 4 each | where each item starts, from the end of this table |

The table is as long as the count at 16 says, not the one at 12. In
`End.dxr` it is 27 longer.

### Item 0: the frames

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | where the frames end |
| 4 | 4 | where they start: 20 |
| 8 | 4 | 0 in every score read: not the number of frames |
| 12 | 2 | 11 |
| 14 | 2 | a channel's record's size: 24 |
| 16 | 2 | the channels: 126 |
| 18 | 2 | varies: not known |

A frame is kept as what changes from the one before, over a table of 132
records that starts as zeros. The first six are special; the 126 sprite
channels follow.

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | this frame's size, these two bytes included; 2 when nothing changes |
| 2 | 2 | how many bytes to change |
| 4 | 2 | from where in the table |
| 6 | | the bytes |
| | | more changes, to the frame's end |

### A sprite's record

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | 16 for every sprite read; 0 for an empty channel |
| 1 | 1 | the ink, in the low six bits |
| 2 | 1 | the foreground colour |
| 3 | 1 | the background colour |
| 4 | 2 | the member's cast, from 1 ([movies.md](movies.md#mcsl-the-casts-a-movie-links)) |
| 6 | 2 | the member |
| 8 | 4 | the item with its span and behaviours; 0 for none |
| 12 | 2 | y, where the registration point goes |
| 14 | 2 | x |
| 16 | 2 | height |
| 18 | 2 | width |
| 20 | 1 | flags, the score window's colour among them *(published)* |
| 21 | 1 | the blend, the other way round: 0 is solid, 255 clear |
| 22 | 2 | not known |

The picture is stretched to the height and width given.

The inks the files use:

| Number | Ink | In the main movie | In film loops |
|---|---|---|---|
| 0 | Copy *(published)* | 119 | |
| 8 | Matte *(published)* | 307 | 274 |
| 32 | Blend *(published)* | | 664 |
| 36 | Background Transparent *(published)* | 344 | 2,563 |

The counts are of a sprite in a frame. The blend goes from 0 to 229
wherever the ink is Blend.

### The special channels

| Record | What | Seen in it |
|---|---|---|
| 1 | the frame's script | a cast and a member, and the item at offset 8 |
| 2 | the tempo | below |
| 3 | the transition | a member that is a transition |
| 4 | a sound channel | nothing |
| 5 | a sound channel | a member that is a sound |
| 6 | the palette | a cast and a member, as a bitmap's |

The tempo's record has a number at offset 4: 5, 9, 15 or 30, frames a
second. It is -1, with 1 after it, in the frames that hold a film, to
wait for the film's end. It is -1 or -2, with 255 or 254 after it, in two
frames of the opening, which wait for something else.

### What is attached

Item 1 is a count, then that many 4-byte numbers: the items with a
sprite's span, one for each stretch of frames it is in. A span begins
with its first frame, its last frame, 0, 0, then its channel, counted
with the special ones from 0 *(published)*. After it come its behaviours
and their settings. Settings are a Lingo property list as text, by the
names the script gives them:
`[#goLabel: "Option", #goMovie: "Battlegammon", ...]`.

### Labels

`VWLB` is a 2-byte count, then for each label its frame and where its
text starts, 2 bytes each, with one more pair for the end; then the text.
Director 8.5 has the text's length before it *(published)*; these files
don't.

## In Reluva

Not read yet.

## Sources and checks

- **Where the facts come from:** the scores of Battlegammon's four movies
  and 101 film loops. Team Earthquake's description
  ([movies.md](movies.md#sources-and-checks)), of Director 8.5, has the
  same header, frames and record. Its sprites' records are longer, with a
  rotation and a skew.
- **How it was checked:** every frame of the 105 scores read to its end:
  154 in the main movie, 11 to 70 in a film loop. The menu, a board on
  each island, the setup screen and the dice were drawn from the score
  and look right.

## Open questions

- Which of the two sound records is Lingo's sound channel 1.
- What the two waits of the opening wait for.
- How Matte and Background Transparent treat a picture's edges and its
  own white, and how a blend is rounded.
- A behaviour's own record in the attached items.
