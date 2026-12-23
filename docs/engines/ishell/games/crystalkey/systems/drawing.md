# The Crystal Key: drawing

> **Status:** partial · **Code:** `src/engines/ishell/game/draw.cpp` · **Checked against:** the code only · **Confidence:** from the code unless marked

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
- **Fields** (`cField`): text, wrapped to their width, in Helvetica 12
  or 14.

### Dissolves

A dissolve goes from what is shown to the next picture, evenly over its
time. Nothing else happens meanwhile.

## In Reluva

The whole screen is drawn again when something changed. Text is in
Reluva's own letters, about as large as the original's.

## Sources and checks

- **Where the facts come from:** the classes `cImage`, `cBox`, `cField`
  and `cShellElement`; the numbers of the filter are in the documents.
  What it does with them is from `QuickTimeEffects.qtx` of QuickTime 4.0.3
  (0x66f82a90, for 32-bit pictures).
- **How it was checked:** by eye, on the logos, the main menu, the intro,
  the credits, every close-up and the round locks.

## Open questions

None.
