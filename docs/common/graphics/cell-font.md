# Letters in cells of 8 by 8

## What it is

A PC's BIOS had letters for its graphics modes, each in a cell of 8 by 8
pixels, and DOS games without a font of their own wrote with those. Every
maker's are its own work. `src/graphics/cell_font.cpp` has a set drawn for
Reluva, for games that wrote with the computer's.

## What Reluva supports

- **ASCII**, from the space to `~`, and the arrow to the right that code
  page 437 has at 0x1a.
- **Drawing** whole cells on CLUT8 surfaces, in a colour for the letter and
  one behind it.
- **Not supported:** the other characters under 32, and those past 126,
  which are code page 437's on most PCs. They show as a hollow box.

## How it was drawn

From [Reluva's own small font](../../../src/graphics/font.cpp), its strokes
made two pixels wide where they go down and the letters a pixel or two
wider, then each tuned by hand. Capitals and figures are 7 pixels high and
stand on the seventh row. Small letters are 5 high, and the last row is for
what hangs below them. The right column is empty in every cell, which keeps
letters apart.

## Sources and checks

- The size of the cells is the BIOS's: 40 letters across 320 pixels and 25
  rows down 200, as the games that use it place them.
- The letters are ours; none is copied from another font.
- `common.unit.text` checks that no two characters look the same, which of
  them reach the last row, and drawing at the surface's edges.
- **Confidence:** Reluva's own.

## Used by

- [AGI](../../engines/agi/games/mumg/systems/text.md).
