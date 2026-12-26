# Jedi Knight: fonts (`.sft`)

> **Status:** decoded · **Code:** `src/engines/sith/formats/font.cpp` · **Checked on:** US retail, all 27 fonts · **Confidence:** confirmed unless marked

## Overview

The interface's fonts, in `Res1hi.gob`'s `ui\sft\`: 17 for text (`small`,
`med`, `large`, the credits', the messages'), and 10 of digits for the
HUD's health, shields and ammunition. Each is a strip of glyphs side by side in
a `.bm` picture ([bm.md](bm.md)), and where each character's glyph is.

## Layout

All numbers little-endian.

### Header

40 bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `SFNT` |
| 4 | 4 | Version: 10 in every file |
| 8 | 4 | The gap after each glyph, in pixels: 0 to 3 (`0x4347d0`) *(from the code)* |
| 12 | 4 | A space's width, in pixels: 0 to 8. A character the C library counts as white space moves the text on this far (`0x43470a`); a tab, to the next multiple of eight spaces, or of 16 pixels where eight spaces are less (`0x4346d3`) *(from the code)* |
| 16 | 4 | The character drawn for one the font lacks: 32 or 63 (a space or `?`), 0 in the digit fonts. If the font lacks it too, the text moves on by the gap alone (`0x434734`) *(from the code)*. A fallback of 32 draws glyph 32, the marker block, not a space: seen in the *Players* list, a player's name with the byte `0x81`, which no font has, drawn with a hollow block in its place *(confirmed)* |
| 20 | 4 | How many ranges of characters |
| 24 | 16 | 0 in every file |

### Ranges

For each range: its first and last character (2 bytes each), then for
each character in it its glyph's x in the strip and its width (4 bytes
each). The text fonts have 14 ranges: 32 (or 33) to 126 or 122, then
accented letters from 161 to 252, in Windows' Western European code page
*(inferred)*. The digit fonts have one, `0` to `:`.

In the text fonts the space's glyph is a small block, a marker, not
blank. The game never draws it: a space moves the text on by the
header's width for one, before any glyph is looked for (`0x4346fb`)
*(from the code)*.

### The strip

A `.bm` picture to the end of the file, with one cel: the glyphs side by
side, as high as the font. The last glyph ends at the strip's right edge
in every font.

## In Reluva

`parseFont` (`src/engines/sith/formats/font.h`) reads one into a `Font`.
The data viewer's Fonts page shows the strip, and sample text spaced as
the game spaces it: the header's gap after each glyph, a space moving on
by the space width, a missing character drawn as the fallback
([Header](#header)). `reluva-tool sith formats <install>` reads them
all. `writeFont` writes one back, so that a translation can give the
game's fonts its letters
([translation.md](../../../../../common/translation.md)).

## Sources and checks

- **Where the facts come from:** the 27 fonts compared: their ranges and
  glyphs read to where the picture starts; sample text drawn with each in
  the data viewer; `JK.EXE`'s reader (`0x434160`) and the code that
  draws text with a font, from `0x4346a0`.
- **How it was checked:** every font read by `reluva-tool sith formats`,
  each glyph inside its strip, and written back the same to the byte
  (the report says where one isn't); `sith.unit.formats` on a font made
  by the test. Seen running: a full subtitle of `03-04A`, two lines in
  `subtitlefont.sft`, drawn by the game and by the viewer, the same to
  the pixel, 5403 lit, none different
  ([smk.md](smk.md#behaviour)).
