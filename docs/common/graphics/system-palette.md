# Windows' system palette

## What it is

A display of 256 colours has one palette, which Windows shares out among
the programs on it. `SystemPalette` (`src/graphics/system_palette.cpp`) is
that palette, on its own, for whatever plays Windows' part.

## What Reluva supports

- Windows' 20 colours, in the first ten and last ten slots, or black and
  white alone when a program asks for the rest (`SYSPAL_NOSTATIC`).
- A program's palette fitted in, in front or behind, and which slot each
  entry got.
- Entries that are reserved, for animation, that name a slot, and that
  don't share one with the same colour.

## How it works

The palette of the program in front may take every slot but Windows' own.
Entry by entry:

1. one that names a slot gets that slot;
2. one whose colour is in a slot already shares it, but for a reserved slot
   or an entry that asks not to;
3. else it takes the next free slot;
4. with none left, it gets the slot with the nearest colour.

A palette behind does the same, but only slots nobody has taken yet are
free. So a program's first entries are the ones it is surest to get.

The nearest colour is the one with the least sum of squared differences
*(guessed)*: Microsoft doesn't say how Windows chooses.

## Sources and checks

- **Confidence:** published: Microsoft's
  [colour palettes](https://learn.microsoft.com/en-us/windows/win32/gdi/color-palettes)
  pages, and
  [`PALETTEENTRY`](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-paletteentry)
  for the flags.
- Those pages say there are 20 colours, 16 of them a VGA's; which slots
  they're in, and the other four, are as commonly listed *(inferred)*. That
  entries are fitted in from the first on is *(inferred)* too.
- **Checked** by `common.unit.windows_formats`.

## Used by

- [Hosted Windows programs](../x86/windows.md) on a display of 8 bits,
  where their engine asks for `useEraGdi()`.
- [Windows for 16-bit programs](../x86/win16-windows.md), always.
- [WinG's halftones](halftone.md) keep Windows' colours in their slots.
