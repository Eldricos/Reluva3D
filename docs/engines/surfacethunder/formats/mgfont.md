# Battleship: Surface Thunder: fonts (`.mgFont`)

> **Status:** decoded · **Code:** `src/engines/surfacethunder/formats/sprite.cpp` · **Checked on:** the English 1.0 release's `Fonts.MGF`: its 31 `.mgFont`, 28 read and 3 in an older layout · **Confidence:** from the code unless marked

## Overview

The game writes everything in 31 fonts in `Fonts.MGF` ([mgf.md](mgf.md)):
Impact at several sizes and looks (`Grey`, `Mo`, `Me`, `Glow`,
`Outline`), Tahoma, Impact italics and Century Gothic. The program names
22 of them
(0x47cd48 to 0x47cf70). A font is a table of its characters' widths and
a sprite of their glyphs ([mgs.md](mgs.md)), and covers characters 0 or
31 to 255 of Windows-1252. The loader is at 0x440c60.

## Layout

All numbers little-endian. The file is a block, read whole and its
offsets made into addresses (0x4419f0), then the palette.

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | The block's size |
| 0x04 | 4 | 0x29de4a12, the mark the loader checks (0x440cc9) |
| 0x08 | 2 | 1; the program never reads it |
| 0x0a | 2 | 1; never read |
| 0x0c | 4 | 0: the program's, the font's number once loaded, by which it is found (0x4419dc) and let go (0x440e3a); the loader's caller sets it (0x440c33) |
| 0x10 | 4 | 3: flags; 0x1, the program's, marks it loaded (0x440d1f, read at 0x4419d6); 0x2 is never read |
| 0x14 | 2 | The first character: 31 or 0 |
| 0x16 | 2 | The last: 255 |
| 0x18 | 2 | How many there are: the last less the first, and one |
| 0x1a | 2 | The font's height, in pixels; its glyphs are taller in most |
| 0x1c | 4 | Where the glyphs' table is, from the start: 0x24 |
| 0x20 | 4 | Where the sprite is, from the start |
| 0x24 | 4 × characters | The glyphs' table |
| | | The sprite, its offsets from its own start, a frame for each character |

Each of the table's entries is two signed 16-bit numbers: how far the
glyph moves the pen on (0x440e80), and how far right of the pen it's
drawn, which can be less than 0 (0x44133c). A character's glyph is the
sprite's frame of the same place *(inferred)*.

The palette follows the block when the sprite's flags have 0x200
(0x440d37), as a sprite's does ([mgs.md](mgs.md#the-palette)).

### The older layout

`Impact5Reg`, `Stencil16Reg` and `Stencil24Reg` start without the 8
bytes from 0x04, and so without the mark: their fields are 8 bytes
earlier than above (the count at 0x10, the table at 0x14). The loader
would refuse them, and the program names none of them. In the game-files test's `classic`, `software` and `arcade` steps,
run with the run command's `-lookups`, which prints each name the
program asks its archives for, the program never asked for any
of them; it asked for 22 of the 28 others.

## Behaviour

Writing a line (0x441220), the program takes the text a byte at a time:
a tab moves the pen nine spaces on, bytes 1 to 5 change the colour
(0x4412bf), and a character outside the font is left out.

## In Reluva

`parseFont` (`src/engines/surfacethunder/formats/sprite.h`) reads a font,
refusing the older layout by name. The data viewer's *Fonts* page shows
every glyph and lines of text set as the game sets them.

```bash
reluva-tool surfacethunder page <install> fonts <out.png>
```

## Sources and checks

- **Where the facts come from:** the program's loader at 0x440c60 and
  its caller 0x440be0, its fix-up at 0x4419f0, its widths at 0x440e80,
  its line drawing at 0x441220 and its lookup by number at 0x4419b0:
  all its reads of a font, from 0x440b00 to 0x441a40; the 31 files
  compared.
- **How it was checked:** the 28 fonts of this layout read, their
  sprites' frames each one character's; text set in them by the viewer
  and looked at (Tahoma, Impact and its looks); the game-files test's
  `readers` step; the unit test `surfacethunder.unit.sprite`.

## Open questions

None open.
