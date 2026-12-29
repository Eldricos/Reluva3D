# The Crystal Key: drawing

> **Status:** partial · **Code:** `src/engines/ishell/game/draw.cpp` · **Checked against:** the code, and a recording for text · **Confidence:** from the code unless marked

## Overview

The screen is 640 x 480. The document's elements are drawn over each
other, and the next picture may be dissolved into.

## How it works

### Layout

Before a display, each element's size and place are worked out within its
parent. `AdjustWidth` and `AdjustHeight` take its file's size
(`GetDataWidth`) or its parent's (`GetLayoutWidth`); a `cDocument`'s own
is its root element's. `AdjustX` and `AdjustY` line it up in its parent:
left, centre, right, top, middle, bottom. Without them it keeps its
`X`, `Y`, `Width` and `Height`.

### Order

An element, then its children in their order. A hidden one hides its
children. One that is `Clipping` cuts itself and its children off at its
`Region`, or at its edges without one *(inferred)*: the lit parts of World
3's round locks have a light corner outside theirs. Without `Clipping` a
`Region` is for the mouse alone, as the close-ups' pictures are only whole
that way *(inferred)*.

### Elements

- **Pictures** (`cImage`): by `Kind`, as they are and cut off (default),
  one cell of a sheet (`DrawFlipbook`: the cells are the element's size,
  counted from 1 along the rows), stretched, or tiled. `Mode` 36 leaves
  out one colour, and 256 uses the picture's alpha.
- **Movies**: the picture for their clock's time.
- **Boxes** (`cBox`): nothing, or one colour with `DrawOpaque`.
  `DrawFilter` runs a QuickTime effect over what is behind. The game's
  only one is `hslb`, 1.3 or 1.51 times as bright, for its buttons.
  Despite the effect's name for it, "Lightness", what is multiplied is the
  colour's largest part. That stops at 255, and the other two keep their
  share of it, so hue and saturation don't change.
- **Fields** (`cField`): text, wrapped to their width. See below.

### Text

`FontName` is Helvetica, for which Windows gives Arial. The names of saved
games, in the two dialogs, have none, and are in Times New Roman *(seen,
not traced)*. `FontSize`, 12 if not given, is the em's size in pixels.
Lines of size 14 are 16 pixels apart *(seen, not traced)*. A line goes on
as long as its words fit the field, the space after the last left out:
"To Save or Replace, click" fills all 176 pixels of its own.

Text begins at the field's left edge and top. What is selected is white on
the system's blue, 0, 120, 215 on the recording's computer.

### Dissolves

A dissolve goes from what is shown to the next picture, evenly over its
time. Nothing else happens meanwhile.

## In Reluva

The whole screen is drawn again when something changed. Text is
in Liberation Sans and Serif, built in
([truetype.md](../../../../../common/truetype.md#built-in-typefaces)).
They are drawn as wide and as high as the original's: at size 12 a pixel
lower than their outlines ask, as Windows has it *(seen, not traced)*.
A field's bytes are letters of the translation's code page, Windows-1252
without one ([translation.md](translation.md)).

## Sources and checks

- **Where the facts come from:** the classes `cImage`, `cBox`, `cField`
  and `cShellElement`; the numbers of the filter are in the documents.
  What it does with them is from `QuickTimeEffects.qtx` of QuickTime 4.0.3
  (0x66f82a90, for 32-bit pictures).
- **The text** was laid over the
  [recording](../REVERSE_ENGINEERING.md#sources), parts 29, 32 and 37: the
  restore and save pages and their dialogs. Beside the picture around it,
  each text is within half a pixel of the original's.
- **How it was checked:** by eye, on the logos, the main menu, the intro,
  the credits, every close-up and the round locks.

## Open questions

None.
