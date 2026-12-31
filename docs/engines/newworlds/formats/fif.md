# Star Trek: New Worlds: fonts (`.fif`, `.fbp`)

> **Status:** decoded · **Code:** `src/engines/newworlds/formats/fif.cpp` · **Checked on:** the six fonts in `fedgui.cat` and `glblgui.cat` · **Confidence:** confirmed unless marked

## Overview

A font is two files under `fnt/` in a GUI archive, packed together in a
pair of containers ([cat.md](cat.md)): the glyph table (`.fif`) and the
glyphs' image (`.fbp`, an ordinary texture, [lbp.md](lbp.md)).

```text
0x28 container (one font)
  0x27 container
    0x26 name.fif   the glyph table
    0x16 name.fbp   the glyphs' image
```

## Layout

### `.fif`

All values little-endian.

```text
char[8]  "FONTPROP"
u16      first code (32 in every font)
u16      glyph count
u32      size: always the line height − 2 (7, 9, 16); its use isn't known
u32      line height in pixels (9, 11, 18)
u32      0 (0x00010101 in fe5pt, probably leftover memory)
glyph count × 16 bytes, for codes first, first + 1, …:
    u32 x, u32 y, u32 width, u32 height   the glyph's box in the image
```

So a file is exactly 24 + 16 × count bytes. Codes are Latin-1 (ISO
8859-1): `final12` holds 32-239, so its last glyph is `ï`. A glyph of
height 0 is missing. Every glyph has the line's full height, laid out in
rows of the image one line high; the width includes the gap to the next
glyph, so text is drawn by placing glyphs side by side. The image is one
pixel wider and taller than the glyphs need.

### `.fbp`

A format 1 texture (8-bit palette, no alpha layer) with the glyphs in
white, anti-aliased edges in greys, on black.

### The fonts

| Font | Archive | Codes | Drawn | Height | Image | Looks |
|---|---|---|---|---|---|---|
| `final12` | `glblgui` | 32-239 | 174 | 18 | 304×109 | the large title font, upper and lower case and accents |
| `fe8pt` | `fedgui` | 32-255 | 189 | 11 | 193×78 | Federation interface text |
| `fe5pt` | `fedgui` | 32-255 | 190 | 9 | 161×64 | small, capitals only (lower-case codes hold capitals) |
| `fedengft` | `glblgui` | 32-255 | 180 | 9 | 161×64 | a rougher `fe5pt`: ten symbols missing (`©` among them), a solid block among the fractions, and squashed 4-pixel accented letters from `à` |
| `feengft2` | `glblgui` | 32-255 | 190 | 9 | 161×64 | like `fe5pt`, laid out differently in its image |
| `fepnttle` | `fedgui` | 32-142 | 89 | 11 | 224×45 | wide capitals for titles; nothing past `}` |

`fedgui.cat` stores `fe5pt` five times, each copy identical (like the
sounds, [wav.md](wav.md#copies)).

## Behaviour

Every side's interface is drawn in the Federation fonts: each race's
interface theme names the same seven font containers (`fepnttle`, `fe8pt`,
`fe5pt`…; STNW.exe's themes, +0xac on,
[interface.md](../systems/interface.md#the-in-game-interface)). The
buttons' labels are in `fe5pt`.

## In Reluva

`src/engines/newworlds/formats/fif.cpp` reads the table; the interface
draws text by each pixel's brightness as its coverage, blending the text
colour by it (the game's own blend isn't traced; nothing else in the
files marks the background) *(inferred)*. The data viewer's fonts page
shows each font's characters and sample text: **Left/Right** picks a
font, **+/-** change the size and **B** outlines each glyph's box; on the
strings page **F** switches between Reluva's built-in font and the game's.
`reluva-tool newworlds fif-info <file.fif | archive.cat>` prints a glyph
table, or lists an archive's fonts. A translation pack's letters a font
lacks are added below its image as it is loaded (`GameFont::addLetters`),
and a letter it has neither way is drawn in its plain form, then as `?`.
Its cells' commonest value is taken as their clear: 1 in `fe5pt`
([translation.md](../systems/translation.md#how-its-drawn)).

## Sources and checks

- **Where the facts come from:** the six fonts themselves (October 2026);
  which fonts each side uses from STNW.exe's interface themes.
- **How it was checked:** all six files are exactly 24 + 16 × their
  count bytes, and `fif-info` and the fonts page draw every glyph from
  its box.

## Open questions

- What the size field is for (a baseline would be 15 in `final12`, not
  16).
