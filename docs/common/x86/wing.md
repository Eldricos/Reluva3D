# WinG

## What it is

`src/emulation/x86/wing.cpp` (`x86::WinG`): `WING32.DLL`, the library
Microsoft gave games of Windows 3.1's time to draw frames by themselves
and copy them to the screen, for programs in the [x86 emulator](README.md).
It's used even if the game has the DLL beside it.

## What Reluva supports

- **Every function:** `WinGCreateDC`, `WinGCreateBitmap`,
  `WinGGetDIBPointer`, `WinGRecommendDIBFormat`, `WinGGetDIBColorTable`,
  `WinGSetDIBColorTable`, `WinGBitBlt`, `WinGStretchBlt`,
  `WinGCreateHalftonePalette` and `WinGCreateHalftoneBrush`.
- **On GDI:** WinG's bitmaps are GDI's DIB sections, so all of
  [GDI](windows.md) draws on them. A game whose windows share an 8-bit
  display's palette, or that draws shapes, needs its engine to call
  `useEraGdi()` too.
- **The format it recommends** is 8 bits, bottom up, on every display.
- **Halftones** are [Reluva's own](../graphics/halftone.md), whose palette
  isn't in the original's order.
- **Not supported here:** `WING.DLL`, which only 16-bit programs use.

## Sources and checks

- **Where the facts come from:** the WinG Programmer's Reference, WinG's
  help file, as
  [web pages](https://rndtrash.github.io/windows-3.11-c-playground/docs/wing/wing5pbu.htm).
- The dither types are numbered from 0 in the order it lists them
  *(inferred)*. It says some displays are best with top-down bitmaps, and
  that programs have to take either; always recommending bottom-up is our
  choice.
- `testWinG` (`common.unit.windows_more`) makes a bitmap as the reference's
  example does, on displays of 8 and 32 bits: its colours set and read,
  pixels written and copied, plain and stretched, a halftone brush painted
  with, and handles and pointers that are wrong. `common.unit.wing` checks
  that the palette has every colour of the cube, that each dither averages
  to its colour, and GDI's pattern brushes.
- No game that uses it has been tried.
- **Confidence:** published unless marked.

## Used by

- Every program given [the media libraries](media-libraries.md).
