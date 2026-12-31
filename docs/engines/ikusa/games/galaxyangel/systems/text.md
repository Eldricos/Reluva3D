# Galaxy Angel: text

> **Status:** done · **Code:** `src/emulation/x86/win32_gdi_text.cpp`, `win32_gdi_era.cpp` and `win32_japanese.cpp` · **Checked against:** the program, run in Reluva's x86 emulator · **Confidence:** from the code unless marked

## Overview

All the game's text is Japanese, in Shift-JIS, drawn with a font of
Windows' own. The game never says which language it is in: it relies on
the PC being set to Japanese.

## How it works

### The code page

Every text call is one of Windows' "A" functions, which take text to be in
the PC's own code page. On a Japanese PC that is 932, Microsoft's
Shift-JIS: a byte from 0x81 to 0x9f or 0xe0 to 0xfc starts a character of
two, and the second can be `\`, `[`, `{` or a letter.

The libraries step through text by `CharNextExA`, `CharPrevExA` and
`IsDBCSLeadByteEx`, which go by that code page (0x62001789 in
`IksBase.dll`; 0x6208e61c, 0x6208e6d1 and 0x620903f7 in `Iks2DGrp.dll`). On
a PC set to a Western language each says that every byte is a character:
the game runs, but shows nonsense *(confirmed)*.

### The font

`ＭＳ ゴシック` (MS Gothic), asked for by that name, with the Japanese
character set and a height of 20 pixels: 15 points at 96 to the inch,
whatever the screen's real figure (0x40ed5e and 0x40ed9d in `GA.exe`).
Another font is 40 high (0x4221e9). It has a fixed width: Western letters
are half as wide as Japanese ones.

`Iks2DGrp.dll` asks `GetObjectA` what the font it was given is, and makes a
second of twice the height from the answer (0x620827c1, 0x620829c0).

### Drawing a character

In `Iks2DGrp.dll`, 0x62084f90. Each character's shape comes from
`GetGlyphOutlineA`, in 65 levels of grey (`GGO_GRAY8_BITMAP`) or in black
and white, from the font of twice the size, and every four of its dots are
made into one. So letters are smooth even where Windows wouldn't smooth
them. The matrix it gives is 1 and 1/65536 across and down, both halves of
each number being 1, which neither turns nor stretches a letter
*(confirmed)*.

In a conversation, lines are 24 pixels apart *(seen, not traced)*.

## In Reluva

The emulated PC is a Japanese one, with
[code page 932](../../../../../common/code-pages.md) and
[a free font](../../../../../common/truetype.md#built-in-typefaces) in MS
Gothic's place, of the same widths but with shapes of its own
([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#by-choice)). The game's own
code draws the text, from `GetGlyphOutlineA`'s pictures. The prologue and the
first conversation read right, with every line in its box *(confirmed)*. The
choice of font is in [PLAN.md](../PLAN.md#decisions).

## Sources and checks

- **Where the facts come from:** version 1.00's `GA.exe`, `IksBase.dll` and
  `Iks2DGrp.dll`, at the addresses given; code page 932 from Microsoft's
  published table.
- **How it was checked:** the prologue and first conversation, read on the
  screen in Reluva. An earlier trial ran the same moments with the Japanese
  and the Western code page, and their screens were compared.

## Open questions

- When the game asks for black and white shapes in place of grey.
- Whether any screen takes typed text.
