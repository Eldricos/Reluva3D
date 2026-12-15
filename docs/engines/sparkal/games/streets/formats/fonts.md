# Streets of SimCity: the bitmap fonts (`.DEF` and `.BMP`)

> **Status:** decoded · **Code:** `src/engines/sparkal/formats/font.cpp` · **Checked on:** the English 1.0 CD's eight · **Confidence:** confirmed unless marked

## Overview

The game's menus and dashboard write with fonts of its own, eight in
`fonts\` on the CD: each a `.DEF` file, a Windows INI file, and the
8-bit Windows bitmap it names, holding every character side by side.
Six are one sans serif in three sizes, small, medium and large
(`SANS_S_*`, `SANS_M_*`, `SANS_L_*`), each in two or three copies, `_3`,
`_4` and `_5`; `MONEYGGE` is the ten digits of the money gauge. The
folder also has `Hatten.ttf`, a TrueType font, not one of these.

The program reads a `.DEF` with `GetPrivateProfileIntA` and
`GetPrivateProfileStringA`, from the font loader at `0x555930`, which
takes the key names from a table at `0x69159c` to `0x691619`: `Pitch`
in `[Header]`, and `Height`, `Language`, `CharacterSet`,
`StartCharacter`, `CharacterCount`, `FontImageFileName` and `RectChars`
in `[Detail 1]` *(from the code)*. It names `sans_l_4.def`, `sans_m_4.def`
and `moneygge.def` among others (`0x69000c`, `0x690eb4`, `0x691024`);
there's no `sans_l_4.def` on the CD.

## Layout

The `.DEF` is text, its lines ended by CR LF, with spaces round the `=`
in `MONEYGGE.DEF` and none in the others:

| Section | Key | What |
|---|---|---|
| `[Header]` | `Name` | The font's name: `SansMediumBlack3`, `BTimes` for the digits |
| | `Pitch` | 1 in the sans fonts, 0 in the digits: their widths proportional or fixed *(inferred)* |
| | `DetailCount` | 1, but 10 in `MONEYGGE.DEF`, which has one `[Detail 1]` all the same; the program has no such key |
| `[Detail 1]` | `Height` | How far apart the lines are: 12, 17, 20, 14 |
| | `Language`, `CharacterSet` | 1 in every font |
| | `StartCharacter` | The first character's code: 32, or 48 for the digits |
| | `CharacterCount` | How many: 224 (32 to 255), or 10 |
| | `FontImageFileName` | The bitmap, beside it: `sans_m_3.bmp` |
| | `RectChars` | Four numbers for each character, commas between: its left, top, right and bottom in the bitmap |

A rectangle's right and bottom are one past its last pixel: the digits'
are 11 wide side by side, from 0 to 110 across a bitmap of 110, and
neighbours share an edge (`98,0,102,16` then `102,0,107,16`). The
codes are Windows's Western code page: the bitmaps draw `ƒ`, `‰`, `Š`,
`é` and the rest where those codes are, and an empty box for the codes
the code page left unused in 1997, 128 (later `€`) among them. A few codes share a rectangle:
172 and 173, and 182 and 183, in each sans font (and 158 with 159, 184
with 182, in the small one). `-` (45) points at a dash away from its
neighbours, `449,38,459,57` in the large font.

The rectangles of the sans fonts are the full height of their row (19,
16 and 13 pixels), the space's 1 pixel tall. Every rectangle is inside
its bitmap.

### The copies

`_3`, `_4` and `_5` of a size are the same characters, with the same
`.DEF` but their names, their greys at other indices of other palettes:
drawn each with its own palette, the medium font's `_3` and `_5` are
the same to the pixel, the others nearly. They're for the game's
palettes, one each *(inferred)*.

### What's drawn

The bitmaps are black characters on white, shaded at the edges. The
white is the colour at the bitmap's top left, the same index round every
character in a font; it's what drawing leaves out *(inferred)*. The
digits are pale on dark boxes, drawn whole.

## In Reluva

`BitmapFont` (`src/engines/sparkal/formats/font.cpp`) reads a `.DEF` as
`GetPrivateProfileString` would (keys in any case, the first of a key
twice), and its bitmap, found beside it in any case; it checks every
character has four numbers and a rectangle inside the bitmap.

- **The data viewer's fonts page** shows each font's bitmap, twice its
  size, with each character's rectangle (R hides them), and lines set
  in it, the colour at its top left left out, each character after the
  last with nothing between, `Height` apart.
- **`reluva-tool sparkal font <file.DEF>`** gives a font's keys and every
  character's rectangle.

## Sources and checks

- **Where the facts come from:** the CD's eight fonts, read with a
  script and their rectangles drawn over their bitmaps; the keys the
  program reads, and how, from its imports and its table of key names.
- **How it was checked:** all eight read by `reluva-tool sparkal font`
  and drawn by the viewer, with Western accents; `sparkal.unit.font`
  reads a font built in the test, its keys in any case and a section
  twice, finds its bitmap beside it, and refuses damaged ones (no
  `[Detail 1]`, a number short, an empty rectangle, a key not a number,
  characters past 255, a character past the bitmap's edge).

## Open questions

- How the game spaces its characters, and what `Pitch`, `Language` and
  `CharacterSet` change.
- Which font the game uses where, and which copy with which palette.
- What the game does for `sans_l_4.def`, which isn't on the CD.
