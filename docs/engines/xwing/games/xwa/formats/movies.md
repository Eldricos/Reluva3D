# X-Wing Alliance: movies and subtitles (`.SNM`, `.SUB`)

> **Status:** decoded · **Code:** `src/video/sanm.cpp`, `src/engines/xwing/formats/text.cpp` · **Checked on:** English 1.0, all 24 movies and both subtitle files · **Confidence:** confirmed unless marked

## Overview

The movies are LucasArts' 16-bit SMUSH, 15 frames a second. Seven short
ones, the front end's, are in the install's `MOVIES/`; the opening is on
both CDs, the prologue's on CD 1 and the battles' on CD 2. The game plays
them through `TGSMUSH.DLL`. Only the opening, `INTRO_FINAL.SNM`, has
subtitles, in a `.SUB` of the same name beside it.

## Layout

The movies' is [LucasArts' 16-bit SMUSH](../../../../../common/video/sanm.md).
They are 640 by 480, or 640 by 400 for the long ones, shown in the
screen's middle *(inferred)*.

### Subtitles

Text, where a line starting `//` is a comment, and an empty one means
nothing. Six lines each:

| Line | What it holds |
|---|---|
| `x, y` | Its place on the 640 by 480 screen; below 0, centred that way |
| `r, g, b` | Its colour |
| `first, last` | The frames it's shown between |
| `size` | The font's: 10, 12, 15 or 20 ([fonts.md](fonts.md)) |
| `!NAME!text`, or text alone | What it says |
| `*` | |

It fades in and out over ten frames.

## In Reluva

`sanm::Decoder` (`src/video/sanm.h`) decodes the movies, and
`parseSubtitles` (`src/engines/xwing/formats/text.h`) reads a `.SUB`. The
data viewer's Movies page plays them with their subtitles, without the
fades. `reluva-tool xwing movies <install> -all` decodes every frame.

In the game itself the original's player runs
([hosting.md](../systems/hosting.md)). Where the decoder differs from it:
[sanm.md](../../../../../common/video/sanm.md#blocks).

## Sources and checks

- **Where the facts come from:** the files, and `TGSMUSH.DLL` and the
  program read in disassembly.
- **How it was checked:** all 24 decode to their last frame. 47 frames
  were compared with the original player's, run in the emulator: 46 are
  the same in every pixel, and one differs in a single pixel. The sound
  is the original's, but for its volume, to within a step or so. `common.unit.sanm` and
  `xwing.unit.formats` read ones made in the tests.
