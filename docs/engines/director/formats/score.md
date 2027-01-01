# Director: the score (`VWSC`, `VWLB`, `SCVW`)

> **Status:** partial · **Code:** `src/engines/director/formats/score.cpp` · **Checked on:** Battlegammon's 4 movies and 101 film loops (Director 6) · **Confidence:** layout confirmed; meanings inferred unless marked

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
| 0 | 4 | where the frames end; up to 2 bytes can follow |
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
| 1 | 1 | the ink, in the low six bits; bit 7: the picture is stretched (0x403a07) |
| 2 | 1 | the foreground colour |
| 3 | 1 | the background colour |
| 4 | 2 | the member's cast, from 1 ([movies.md](movies.md#mcsl-the-casts-a-movie-links)); -1 in a film loop: its own |
| 6 | 2 | the member |
| 8 | 4 | the item with its span and behaviours; 0 for none |
| 12 | 2 | y, where the registration point goes |
| 14 | 2 | x |
| 16 | 2 | height |
| 18 | 2 | width |
| 20 | 1 | flags, the score window's colour among them *(published)* |
| 21 | 1 | the blend, the other way round: 0 is solid, 255 clear |
| 22 | 1 | bit 4: the sprite is mixed with what is behind it, by its blend |
| 23 | 1 | not known |

With bit 7 of byte 1 the picture is stretched to the height and width
given. Without it a bitmap keeps its own size, whatever they are: scripts
know the bit as `the stretch of sprite` (0x498c07). In Battlegammon's main
movie 76 sprites, counted in each frame, have another size than their
picture and no such bit.

The inks the files use:

| Number | Ink | In the main movie | In film loops |
|---|---|---|---|
| 0 | Copy *(published)* | 119 | |
| 8 | Matte *(published)* | 307 | 274 |
| 32 | Blend *(published)* | | 664 |
| 36 | Background Transparent *(published)* | 344 | 2,563 |

The counts are of a sprite in a frame. The blend goes from 0 to 229
wherever the ink is Blend. Without the mark at 22 the blend counts for
nothing (0x401f44): the menu's sprites have 255 there and are solid.
[stage.md](../systems/stage.md#drawing-a-frame) says what the inks do.

### The special channels

| Record | What | Seen in it |
|---|---|---|
| 1 | the frame's script | a cast and a member |
| 2 | the tempo | below |
| 3 | the transition | a member that is a transition |
| 4 | sound channel 2 | nothing |
| 5 | sound channel 1 | a member that is a sound |
| 6 | the palette | a cast and a member, as a bitmap's but one lower ([palettes.md](palettes.md#where-they-are)) |

A cast and a member are the record's first 4 bytes. Each record also has
the number of an item, as a sprite's has: at offset 4, but at 0 for the
tempo and 16 for the palette.

The tempo's record has a number at offset 4 and, in the signed byte at 6,
what it is of (0x4bec29, 0x43bcb3):

| Byte 6 | The number |
|---|---|
| -10 | frames a second: 9, 15 and 30 are used |
| -9 | seconds to wait: 5, in `End.dxr` |
| -8 | none: a click or a key is waited for; not used |
| -1, -2 | the cue point to wait for in sound channel 1 or 2 |
| 1 and up | the cue point to wait for in that sprite channel's film |

A cue point is counted from 1; -1 is the next one and -2 the sound's or
the film's end. The frames that hold a film wait for its next, and two
frames of the opening for a sound's.
[stage.md](../systems/stage.md#waiting) says how the waits go.

### What is attached

Item 1 is a count, then that many 4-byte numbers: the items with a
sprite's span, one for each stretch of frames it is in. Some of them no
frame uses.

| Item | What |
|---|---|
| the span's | 4 bytes each: its first frame, its last frame, 0, 0, its channel, counted with the special ones from 0; then more, not worked out |
| the next | its behaviours, 8 bytes each: the script's cast (2) and member (2), and the item with its settings (4), 0 for none. Empty for none |

Settings are a Lingo property list as text, with one to four zeros after
it, by the names the script gives them:
`[#goLabel: "Option", #goMovie: "Battlegammon", ...]`.

All 953 spans that a frame uses begin and end with the frames that use
them, in the channel given *(confirmed)*. A sprite has one behaviour or
none, but for a few with two.

### Labels

`VWLB` is a 2-byte count, then for each label its frame and where its
text starts, 2 bytes each, with one more pair for the end; then the text.
Director 8.5 has the text's length before it *(published)*; these files
don't.

## In Reluva

`src/engines/director/formats/score.cpp` (`Score`) reads a movie's score
or a film loop's into its frames, each whole, and the spans with their
behaviours; `readLabels` its labels. A score whose records aren't of 24
bytes, as in other versions of Director, is refused by name.

`reluva-tool director score <file>` lists the frames, or what is in the
channels of one, and `reluva-viewer` draws them. Playing one is in
[stage.md](../systems/stage.md).

## Sources and checks

- **Where the facts come from:** the scores of Battlegammon's four movies
  and 101 film loops. What the tempo and the mark at 22 mean is from
  Director 6's player, `Battlegammon.exe`, at the addresses given (loaded
  at 0x400000). The mark is set just where the blend is neither 0 nor the
  menu's 255. Team Earthquake's description
  ([movies.md](movies.md#sources-and-checks)), of Director 8.5, has the
  same header, frames and record. Its sprites' records are longer, with a
  rotation and a skew.
- **How it was checked:** every frame of the 105 scores read to its end:
  154 in the main movie, 11 to 70 in a film loop. The menu, a board on
  each island, the setup screen and the dice were drawn from the score
  and look right. Every member the movies' scores name is there and of the
  kind its place asks for, but one: a script on a sprite of frame 36 of
  `Battlegammon.dxr` that is off the stage. `director.unit.score` reads
  scores made in code, whole, cut at each byte and damaged.

## Open questions

- The rest of a span, 24 bytes or more.
