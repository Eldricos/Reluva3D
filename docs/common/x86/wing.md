# WinG

## What it is

`src/emulation/x86/wing.{h,cpp}`: Microsoft's WinG (`wing32.dll`, 1994),
which gave Windows 3.1's games, and Windows 95's first, a bitmap to draw
in as plain memory and a fast way to show it. For programs run in the
[x86 emulator](README.md).

## What Reluva supports

- All ten functions, on the DIB sections, blits and palettes of
  [GDI32](windows.md).
- `WinGRecommendDIBFormat` recommends 8 bits a pixel, the top row first:
  no format is faster than another here, and 8 bits is what every version
  of WinG has. `WinGCreateBitmap` makes 8, 16, 24 and 32 bits.
- `WinGCreateHalftonePalette` holds every colour of the 6 by 6 by 6 cube,
  Windows' twenty and a range of greys, and
  `WinGCreateHalftoneBrush` mixes the cube's shades in the three patterns
  asked for by name.
- **Not supported:** 16-bit programs, whose library is `wing.dll`, as the
  emulator runs 32-bit ones only.
- **Not the same as WinG's:** where in the palette each colour is, and
  which of a brush's pixels are the brighter. The guide says not to depend
  on the first and doesn't give either; a program with WinG's own table of
  the palette's order built in, as the guide suggests for dithering a
  picture, would show wrong colours on an 8-bit screen.

## How it works

- The palette's opposite entries (0 and 255, 1 and 254) are opposite
  colours, as the guide says they are when inverted, but for
  Windows' twenty, which are its own. The 14 greys at each end of the cube
  are Reluva's choice *(inferred)*.
- The guide calls the brushes ordered dithers, two of dispersed dots and
  one of a clustered dot. The dispersed ones here are in Bayer's order, the
  clustered one is a dot grown from the middle *(inferred)*.

## Sources and checks

- **Where the facts come from:** Microsoft's WinG Programmer's Reference,
  the help file of WinG 1.0's SDK, in a
  [converted copy](https://rndtrash.github.io/windows-3.11-c-playground/docs/wing/).
  Its samples' source wasn't used. The dither types' values are the order
  it lists them in *(inferred)*.
- `common.unit.wing` makes a bitmap as the guide has a program do, draws in
  it and shows it, copied and stretched; checks the palette against the
  cube and its opposites, and that each brush averages to its colour; and
  checks GDI's pattern brushes.
- No game that uses it has been tried.
- **Confidence:** published unless marked.

## Used by

- Every program given [the media libraries](media-libraries.md).
