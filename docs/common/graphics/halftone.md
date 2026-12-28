# WinG's halftones

## What it is

WinG gave programs on 256-colour displays one palette good for showing any
colour, and patterns of its colours that look like another from afar.
`src/graphics/halftone.cpp` makes both.

## What Reluva supports

- **The palette:** 216 colours, six steps each of red, green and blue;
  Windows' 20, in their own slots; and greys in the rest.
- **The patterns:** a colour as 8 by 8 slots, by an ordered dither of 4x4
  or 8x8 places spread out, or of 4x4 places clustered in a dot.
- **Not supported:** the original's order. Its reference says not to rely
  on one, but a picture made beforehand for WinG's palette, or a program
  with WinG's own table from colours to slots compiled in, will show wrong
  colours until that order is known.

## How it works

The palette is laid out so that slots `i` and `255 - i` are opposite
colours, all but Windows' own, so inverting a slot's bits inverts its
colour. The 8 corners of the colour cube are Windows' colours already; the
other 208 go in pairs from the ends inwards, then 28 greys in the middle.

A pattern takes, for each of red, green and blue, the step below or the
step above the one wanted, the latter in as many places as it's far on its
way there.

## Sources and checks

- **Where the facts come from:** the WinG Programmer's Reference, WinG's
  help file, as
  [web pages](https://rndtrash.github.io/windows-3.11-c-playground/docs/wing/wing81uv.htm):
  the six steps, Windows' colours and greys, that it's an identity palette,
  and that it inverts correctly.
- Which slot each colour is in, and the greys chosen, are ours
  *(guessed)*. The reference doesn't give the dithers' matrices either:
  they're the usual ones *(guessed)*.
- `common.unit.windows_formats` checks that the palette fits a display slot
  for slot, its opposites, every step's slot, and that each dither's
  pattern averages to the colour asked for.
- **Confidence:** published unless marked.

## Used by

- [WinG](../x86/wing.md).
