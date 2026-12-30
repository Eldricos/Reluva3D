# Battleship: Surface Thunder: sprites (`.mgs`)

> **Status:** decoded · **Code:** `src/engines/surfacethunder/formats/sprite.cpp` · **Checked on:** the English 1.0 release's `Sprites.mgf`: all 74 `.mgs`, every frame read to its end and looked at · **Confidence:** from the code unless marked

## Overview

The overlays, buttons, meters and icons drawn over the game are 74
sprites in `Sprites.mgf` ([mgf.md](mgf.md)), named by the program
(`BS2Logo.mgs`, `PU_Turbo.mgs`, `MapShipRed.mgs`, 0x47a210 to 0x47a36c)
and the menu screens' `.fem` files. A sprite is one or more frames of
one size, each a byte a pixel into a palette of its own, with an alpha a
pixel in most. The fonts' glyphs are sprites of the same kind
([mgfont.md](mgfont.md)). The loader is at 0x449790, and frames are
drawn at 0x4499a0.

## Layout

All numbers little-endian.

### The header

The file is a block, read whole and its offsets made into addresses
(0x44aa30), then the palette.

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | The block's size: the file's, less the palette |
| 0x04 | 4 | 0x7851de34, the mark the loader checks (0x4497e4) |
| 0x08 | 4 | 0x01000002 in every file; the program never reads it |
| 0x0c | 4 | Flags: 0x2209 in 64 files, 0x2201 in 10 (below) |
| 0x10 | 12 | 0xffffffff then 0s in sprites; 0s in fonts'; never read |
| 0x1c | 2 | Width, in pixels |
| 0x1e | 2 | Height |
| 0x20 | 2 | 0x53 in every sprite of one frame, 0x52 in every one of more, 0 in fonts'; never read |
| 0x22 | 2 | The number of frames |
| 0x24 | 4 | Its palette's colours once loaded; a pointer the files have stale values in |
| 0x28 | 4 | Where the frames' table is, from the block's start: 0x2c in most |

The flags the program looks at:

| Bit | What |
|---|---|
| 0x1 | A palette follows the block (0x44987f) |
| 0x8 | Each frame has an alpha a pixel (0x449b7f) |
| 0x20 | Set by the program once the frames are in a 3D card's textures (0x45b5e5): then drawn through them (0x449af5, 0x45aef0) |
| 0x80 | Set with 0x20 for a sprite over 256 pixels a side, cut into 256-pixel tiles and drawn tile by tile (0x45bba1, 0x45af91) |
| 0x100 | Its frames put in the textures by another drawing (0x449fe0, 0x45b8b7); no file has it |
| Bit 31 | Never put in the textures (0x4499d4, 0x44aa87); no file has it |
| 0x200 | A font's sprite has its palette after the font (0x440d37) |

### The frames' table

12 bytes a frame:

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | 0 in every frame: the program's, the frame's place in its texture once there, x in the low 16 bits and y in the high (0x45b7b3, 0x45b7be; read at 0x45b193) |
| 0x04 | 4 | Where the frame's pixels are, from the block's start; once in a texture, the texture (0x45b7c6) |
| 0x08 | 4 | Where its alphas are, or 0xffffffff for none |

### A frame's pixels

The rows from the top, coded in 16-bit words (0x449be9):

| Word | What |
|---|---|
| 0xffff | An empty row: on to the next |
| 0xfffe | The next word is a number of rows to skip |
| Any other | The x where the row's one span starts; the next word is how many pixels it has, then a byte for each, and a 0 to make them even; then on to the next row |

A row has one span at most. The frame ends once the last row is
passed; nothing marks its end. Each pixel is an index into the palette;
without alphas, index 0 isn't drawn (0x449d33).

### A frame's alphas

With flag 0x8, an alpha for each of the frame's pixels, in the same
order and padded the same way, from the table's second offset: 0 not
drawn, 255 opaque.

### The palette

After the block, with flag 0x1: its length in 4 bytes, then:

| Offset | Size | Field |
|---|---|---|
| 0x00 | 1 | Its kind, by its low 4 bits (0x44adc0): 2 in every file, three bytes an entry |
| 0x01 | 1 | 0 |
| 0x02 | 2 | The number of entries: 2 to 256 |
| 0x04 | 2 | The first entry's index: 0 in every file |
| 0x06 | 2 | 0xffff |
| 0x08 | 3 × entries | Red, green and blue |

The program turns them into the screen's pixel format as it loads them;
the other kinds (1, 3 to 5) are what it would read from other files.

## In Reluva

`parseSprite` (`src/engines/surfacethunder/formats/sprite.h`) reads a
sprite into whole frames, and `spriteFrameToImage` gives a frame as RGBA.
The data viewer's *Sprites* page shows each sprite, frame by frame.

```bash
reluva-tool surfacethunder page <install> sprites <out.png>
```

## Sources and checks

- **Where the facts come from:** the program's loader at 0x449790, its
  fix-up at 0x44aa30, its drawing at 0x4499a0 and its palettes at
  0x44adc0, and the code that puts sprites in a 3D card's textures
  (0x45b450 to 0x45bbad) and draws them from there (0x45aef0); every
  piece of code that reads a sprite, for the fields nothing reads; the
  74 files compared.
- **How it was checked:** every frame of every sprite read as above,
  each ending where the next part starts, the alphas as long as their
  pixels; frames drawn by the viewer and looked at (the logo, the
  power-up icons, the meters); the game-files test's `readers` step;
  the unit test `surfacethunder.unit.sprite`.

## Open questions

None open.
