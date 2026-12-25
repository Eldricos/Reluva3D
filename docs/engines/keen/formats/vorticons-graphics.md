# Commander Keen: episodes 1 to 3's graphics (`EGAHEAD`, `EGALATCH`, `EGASPRIT`)

> **Status:** decoded · **Code:** `src/engines/keen/vorticons/graphics.cpp`, `src/engines/keen/vorticons/lzw.cpp` · **Checked on:** the three games' nine files, release 1.31 · **Confidence:** confirmed unless marked

## Overview

`EGAHEAD` says where everything is. `EGALATCH` has the letters, tiles and
pictures, in four [planes](../../../common/graphics/ega.md): what the game
keeps in the card's own memory. `EGASPRIT` has the sprites, with a mask as
a fifth plane. In episode 1 the last two are packed; in 2 and 3 they aren't.

| | Episode 1 | 2 | 3 |
|---|---|---|---|
| Letters | 256 | 256 | 256 |
| Tiles | 611 | 689 | 624 |
| Pictures | 18 | 18 | 14 |
| Sprites | 119 | 134 | 148 |

## Layout

All numbers are little-endian.

### `EGAHEAD`

| Offset | Type | What |
|---|---|---|
| 0x00 | u32 | bytes in a plane of `EGALATCH` |
| 0x04 | u32 | bytes in a plane of `EGASPRIT` |
| 0x08 | u32 | where the pictures' table is in this file |
| 0x0c | u32 | where the sprites' table is |
| 0x10 | u16, u32 | letters: how many, and where in each plane |
| 0x16 | u16, u32 | full screens: none in any of the three |
| 0x1c | u16, u32 | tiles |
| 0x22 | u16, u32 | pictures |
| 0x28 | u16, u32 | sprites |
| 0x2e | u16 | not 0 if the other two files are packed (0x6e1b) |

A **picture's** entry is 16 bytes: its width in bytes and its height (u16
each), where it is in each plane (u32), and its name (8 characters).

A **sprite's** entry is four of 32 bytes, for the four places its left edge
can be in a byte, two pixels apart. Only the first has a picture. The others
repeat what the first says, a byte wider, and the game makes their pictures
as it loads, each two pixels further right.

| Offset | Type | What |
|---|---|---|
| 0x00 | u16, u16 | width in bytes, height |
| 0x04 | u16, u16 | where it is in each plane: bytes, and 16 times as many |
| 0x08 | u16 × 4 | the part that touches things: left, top, right, bottom, in 256ths of a pixel |
| 0x10 | 12 characters | its name |
| 0x1c | u16, u16 | a place to be drawn from *(published)*: 0 in every sprite |

### The planes

- **Letters** are 8 × 8, 8 bytes to a plane, one after another.
- **Tiles** are 16 × 16, 32 bytes to a plane.
- **Pictures and sprites** are where their entries say, rows from the top.
- **A sprite's mask** is the fifth plane: a set bit is see-through.

In episode 2, some see-through pixels of a few sprites have a colour too.
The original mixes that into what's behind: it keeps the screen's bits
where the mask is set, then adds the picture's *(from the code)*.

### Packing

Episode 1's `EGALATCH` and `EGASPRIT` are packed by LZW: the size unpacked
(u32), the longest a code gets in bits (u16; 12), then codes, their top bit
first.

- Codes start 9 bits long. 0 to 255 are bytes; 256 is an error, 257 the
  end; 258 on are strings, each the one before it and the first byte of the
  next.
- The codes grow a bit when the strings, the first 258 counted, reach one
  less than that length can hold. At the longest, no more are added.

## In Reluva

- `readGraphics` turns it all into pictures, a byte to a pixel, its colour,
  with 16 more for see-through. A file that's cut short or points outside
  itself is an error.
- See-through pixels with a colour keep it, and are drawn as the original
  does. The data viewer shows them as see-through.
- Seen in the data viewer; listed by `reluva-tool keen check`, and written as
  PNG by `reluva-tool keen export`.

## Sources and checks

- **Published:** ModdingWiki's
  [header](https://moddingwiki.shikadi.net/wiki/Commander_Keen_EGA_Header)
  and [LZW](https://moddingwiki.shikadi.net/wiki/Commander_Keen_1-3_LZW_compression)
  pages.
- **From the code:** episode 1's program, for the packed word, what the
  loader does with the sprites' copies, and the mask.
- **Checked:** the packed files unpack to just the size they state, and the
  tables fill the planes to their ends. The tiles and letters of all three
  match the games' own screens in DOSBox, pixel for pixel
  ([levels](vorticons-levels.md#sources-and-checks),
  [texts](vorticons-texts.md#sources-and-checks)); the pictures and sprites
  were looked at. `keen.unit.vorticons` covers the
  packing and a made-up set; `keen.keen1.gamedata.data` (and 2's and 3's)
  keeps a digest of every picture.
