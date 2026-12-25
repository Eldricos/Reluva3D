# An 8x8 font for DOS games

## What it is

Letters for games that wrote with the PC's own, which were in its ROM and
not in the game's files. `src/graphics/pc_font.cpp` (`reluva::pc_font`).

## What Reluva supports

- Printable ASCII, 8x8 pixels each, and drawing it on a surface of 8-bit
  colours.
- Anything else is blank: the ROM's faces, card suits and arrows, and
  accented letters and box lines, aren't drawn.

## How it works

IBM's letters belong in its ROM, so these are Reluva's own: made from its
small [built-in font](../../../src/graphics/font.h) of 5x9 by doubling the
strokes, and redrawing by hand the characters that closed up. They're in the
ROM's style, in this way:

- strokes two pixels wide, one pixel high;
- capitals and figures seven rows high, small letters five, and one row
  under the line for tails;
- a column kept clear on the right, so letters stand apart, but for the
  underline, which joins up.

So a game's text takes the same room as it did, and reads much the same, but
isn't the same pixel for pixel.

## Sources and checks

- **Where the facts come from:** the size, and that programs could find the
  letters in the ROM, are from Wheel of Fortune's program, which reads them
  there at `F000:FA6E`. No other font was looked at or copied to draw it.
- **How it was checked:** `common.unit.dos`: every character is there, each
  differs from the rest, and none touches the next. By eye, in the testbed.
- **Confidence:** from the code.

## Used by

- The testbed: D for its DOS screen (`reluva-viewer testbed`).
- Wheel of Fortune, so far in its data viewer
  ([screen.md](../../engines/wof/systems/screen.md#letters)).
