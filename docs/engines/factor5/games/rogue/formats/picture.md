# Rogue Squadron 3D: pictures and fonts (`backdrop/`, `fonts/`)

> **Status:** decoded · **Code:** `src/engines/factor5/formats/picture.cpp` · **Checked on:** English 1.3, all 110 files · **Confidence:** confirmed unless marked

## Overview

One picture to a file: 94 backdrops in `data/backdrop/`, 15 fonts in
`data/fonts/` and one, `dbg_font`, in `dbg_data`. Of the backdrops, 61 are
plain JPEG files; the rest and the fonts are as below. The game's
[sprites](sprites.md) and [textures](hmt.md) store their pixels the same
way.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | Format, below |
| 1 | 1 | Flags: `0x80`, colours with alpha |
| 2 | 2 | 0 |
| 4 | 2 | Width |
| 6 | 2 | Height |
| 8 | 4 | 0 |
| 12 | | The palette, for formats 0 and 1; then the pixels, from the top left |

Nothing follows the pixels.

### Formats

| Format | A pixel |
|---|---|
| 0 | 4 bits, into 16 colours; the left one in the byte's high half |
| 1 | 8 bits, into 256 colours |
| 2 | 16 bits, little-endian: 5 of red, 6 of green, 5 of blue |
| 3 | Red, green, blue, and alpha with flag `0x80` |
| 4 | 4 bits of grey |
| 5 | 8 bits of grey |

A palette's colours are red, green, blue, and alpha with flag `0x80`.
Lines aren't padded; at an odd number of pixels, the last half byte is
unused.

### A font

A column of glyphs, one under another, all of the font's width: `normal10`
is 14 by 784. How high a glyph is, how wide each one, and which characters
they are isn't in the file; the program knows *(inferred)*.

## In Reluva

`factor5::parsePicture`. The data viewer's *Pictures* page shows them.

## Sources and checks

- **Where the facts come from:** the files' bytes; the sprites' records,
  which name the same formats.
- **How it was checked:** each file's size is what its header comes to,
  and each picture was looked at. `factor5.unit.formats` decodes one of
  each format.

## Open questions

- Where the program keeps the fonts' measures.
