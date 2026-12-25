# Commander Keen: episodes 4 and 5's graphics (`EGAGRAPH`)

> **Status:** decoded · **Code:** `src/engines/keen/galaxy/graphics.cpp` · **Checked on:** the two games' files, release 1.4 · **Confidence:** confirmed unless marked

## Overview

One file of thousands of parts, each packed by itself: pictures, sprites,
tiles, fonts, texts, the opening's giant letters and the recorded demos.
Where each starts, and how it's packed, is in the
[program](galaxy-program.md).

## Layout

### Which part is what

| What | Episode 4 | 5 |
|---|---|---|
| Sizes of the pictures, masked pictures and sprites | 0 to 2 | 0 to 2 |
| Fonts | 3 to 5 | 3 to 5 |
| Pictures | 6 on, 115 | 6 on, 93 |
| Masked pictures | 3 after them | 3 after them |
| Sprites | then 397 | then 346 |
| 8 × 8 tiles, all in one | 521, 104 of them | 448 |
| 8 × 8 tiles with masks | 522, 20 | 449 |
| 16 × 16 tiles, the back layer's | 523 on, 1,296 places | 450 on, 1,512 |
| 16 × 16 tiles with masks, the front's | 1,819 on, 2,916 | 1,962 on, 2,952 |
| [Text screens](text-screens.md): on leaving, too little memory | 4,735, 4,738 | 4,921, 4,924 |
| Giant letters | 4,736, 4,737 | 4,922, 4,923 |
| [Texts](galaxy-texts.md) | 4,739 to 4,745 | 4,914 to 4,920 |
| Stars | none | 4,925 |
| Demos | 4,746 to 4,750 | 4,926 to 4,930 |

Many places have no part: 1,127 and 1,822 of episode 4's 16 × 16 tiles are
there.

### Packing

A part starts with its size unpacked (u32), then is packed with the
program's dictionary. The tiles, 8 × 8 ones too, don't state a size: it's in
the program's code (0x13965 in episode 4, 0x14900 in 5). For episode 4's
8 × 8 tiles the code asks for 108, 4 more than there are in the part.

### Pictures, sprites and tiles

All are in [planes](../../../common/graphics/ega.md), rows from the top. Those
with a mask have it first, a set bit see-through, then the four colours.

- **Pictures' sizes:** a width in bytes and a height (u16 each).
- **Sprites' sizes:** nine words:

| Word | What |
|---|---|
| 0, 1 | width in bytes, height |
| 2, 3 | where it's drawn from its place: right and down, in 16ths of a pixel |
| 4 to 7 | the part that touches things: left, top, right, bottom, in 16ths of a pixel |
| 8 | how many places in a byte it's kept ready at: 1, 2 or 4 |

### Fonts

A height (u16), where each of 256 letters is (u16), how wide each is in
pixels (u8), then the letters' rows, each filled up to whole bytes. The three
are 10, 7 and 20 high.

### Giant letters

Two pictures 200 high that the opening scrolls past, 1,664 and 668 wide, in
black and one colour: the height, the width, where each line is (u16), and
the lines. A line is how many pixels are black, how many aren't, and so on by
turns, up to FFFFh.

### Stars

Episode 5's exploding galaxy: four lists of 4,000 words, for each star its
place across, its speed across, its place down and its speed down, in 128ths
of a pixel. A star off the 320 × 200 screen isn't drawn (0xf5df).

### Demos

The level (u16), how many bytes follow (u16), then pairs of a length and what
was held for it:

| Bits | What |
|---|---|
| 0, 1 | left or right: 0, 1 for neither, 2 |
| 2, 3 | up or down, the same |
| 4 on | the buttons *(inferred)* |

What a length counts isn't known yet.

## In Reluva

`readGraphics` turns it all into pictures, a byte to a pixel, 16 for
see-through. Everything's read when the game is loaded, in a few
hundredths of a second, where the original reads parts as it needs them.
Seen in the data viewer; `reluva-tool keen check` lists it, and
`reluva-tool keen export` writes it as PNG.

## Sources and checks

- **Published:** ModdingWiki's page on
  [EGAGRAPH](https://moddingwiki.shikadi.net/wiki/EGAGraph_Format). It says
  that only the 16 × 16 tiles lack a size; these games' 8 × 8 ones do too.
- **From the code:** the tiles' sizes, the letters and the stars.
- **Checked:** every part unpacks to just the size it states, and each line
  of the giant letters adds up to their width. Pages of help
  match DOSBox's pixel for pixel, their pictures and letters among them
  ([texts](galaxy-texts.md#sources-and-checks)). The rest was looked at.
  `keen.unit.galaxy` covers a made-up file; the game-files tests keep digests.

## Open questions

- What a demo's lengths count, and which bits are which buttons: for
  phase 3, with the games' clock.
- Why the code asks for 4 tiles more than episode 4's 8 × 8 part has.
