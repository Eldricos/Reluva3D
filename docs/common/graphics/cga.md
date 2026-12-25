# The Color Graphics Adapter (CGA)

## What it is

IBM's first colour card for the PC, and the look of most early DOS games:
320x200 in four colours. `src/graphics/cga.cpp` (`reluva::cga`) has its
colours and reads its pictures.

## What Reluva supports

- Its 16 colours, and the 320x200 mode's three sets of four, dim or bright,
  with any background.
- Pictures of 2 bits a pixel, turned into a surface of 0 to 3.

Not done: the 640x200 mode, text modes, the colours a television made of
fine patterns, and the card's memory, where even rows come first and odd
ones from 0x2000.

## The format

**The colours** by number: 1 is blue, 2 green and 4 red, each `0xaa`; 8 adds
`0x55` to all three. The exception is 6, which monitors showed as brown,
with half the green: `0xaa5500`.

**The 320x200 mode's** colour 0 is any of the 16, and the rest are one of:

| Set | Dim | Bright |
|---|---|---|
| Palette 0 | 2 green, 4 red, 6 brown | 10, 12, 14 (yellow) |
| Palette 1 | 3 cyan, 5 magenta, 7 light grey | 11, 13, 15 (white) |
| With the colour signal off (mode 5) | 3 cyan, 4 red, 7 light grey | 11, 12, 15 |

**A picture's** bytes hold four pixels each, the leftmost in the highest two
bits, in whole bytes to a row.

Its pixels weren't square: see [screen-shape.md](screen-shape.md).

## Sources and checks

- **Where the facts come from:** Wikipedia's
  [Color Graphics Adapter](https://en.wikipedia.org/wiki/Color_Graphics_Adapter)
  for the colours, and ModdingWiki's
  [CGA Palette](https://moddingwiki.shikadi.net/wiki/CGA_Palette) and
  [Raw CGA Data](https://moddingwiki.shikadi.net/wiki/Raw_CGA_Data) for the
  sets and the memory, all read December 2026. The order of the pixels in a
  byte is from Wheel of Fortune's pictures *(confirmed)*.
- **How it was checked:** `common.unit.dos`, on pictures made in the test;
  the colours by eye in the testbed.
- **Confidence:** published unless marked.

## Used by

- The testbed: D for its DOS screen (`reluva-viewer testbed`).
- No engine yet. Wheel of Fortune's will
  ([pictures.md](../../engines/wof/formats/pictures.md)).
