# Knights of the Old Republic: texture settings (`.txi`)

> **Status:** partial · **Code:** none yet · **Checked on:** US 1.0, all 11,814 TXI texts: the 5,616 TXI files and the text after the pixels of 6,198 TPC files · **Confidence:** confirmed unless marked

## Overview

A TXI is a short text of keywords saying how a texture is drawn: whether
it has mipmaps, how it blends, which cube map it reflects, how its
frames are timed, and for a font where each character lies. It comes in
two places:

| Where | Texts | What |
|---|---|---|
| TXI files in the lightmaps' 13 BIFs | 5,586 | One for each lightmap TGA, of its name ([lightmaps](tpc.md#lightmaps-and-other-tga-pictures)) |
| TXI files in `textures.bif` | 28 | 14 for the water and acid TGAs of their names; 14 with no texture of their name |
| TXI files in `templates.bif` and `swpc_tex_gui.erf` | 2 | `grass` (whose TPC has no text of its own) and `lbl_menudarr` (no texture) |
| After a [TPC](tpc.md#the-text-after-the-pixels)'s pixels | 6,198 | 1,470 in the interface's pack and 1,576 in each world pack |

The 14 in `textures.bif` with no texture of their name include two
procedural ones, `distortiontex` and `filmnoisetex`, and `grassinfo`,
which isn't keywords at all ([Lines](#lines)).

## Layout

### Lines

- ASCII text, all printable but for tabs, its lines separated by CR LF,
  never a bare CR or LF. The last line has no line ending in 19 of the
  30 TXI files outside the lightmaps' BIFs and in 864 of the 6,198 TPC
  texts (324 of them one line long); every lightmap's ends with one.
- A line is a keyword, a space and its values, separated by spaces or
  tabs. Blank lines come between groups in some.
- Keywords are spelt with capitals here and there, so this page counts
  them without case: `Bumpmaptexture` (48 lines), `Bumpyshinytexture`
  (48), `Decal` (1), `Type` (3); `spacingR` and `spacingB` in every font.
- A keyword can come twice in a text: `mipmap 0` in `lbl_menudarr` and
  `lsf_lit01`, `bumpyshinytexture` in `lsf_glowstatic` and
  `lsf_glowwalk03`, `downsamplemax` in `m50aa_01a_a000b4`.
- Four keywords are followed by lines of numbers, as many as their value
  says: `channelscale` and `channeltranslate` (one number a line), and
  `upperleftcoords` and `lowerrightcoords` (three a line). But in
  `LMA_caus01`, in all three world packs, `channelscale 1` and
  `channeltranslate 1` are each followed by four. No other lines start
  with a number, but in `grassinfo`, whose one line of text is `3`,
  `grass` and eight numbers.

### Keywords

Every keyword seen, with the lines it's on, where they are and the
values. "Lightmaps" are the 5,586 lightmaps' TXI files, "files" the 30
other TXI files, "TPC" the texts after TPC pixels (each world pack's
counted three times, once for each).

| Keyword | Lines | Lightmaps, files, TPC | Values |
|---|---|---|---|
| `mipmap` | 8,407 | 5,586, 9, 2,812 | `0` |
| `downsamplemax` | 7,319 | 5,586, 5, 1,728 | `0` |
| `compresstexture` | 5,806 | 5,474, 1, 331 | `0` |
| `islightmap` | 5,771 | 5,474, 0, 297 | `1` |
| `envmaptexture` | 1,014 | 0, 0, 1,014 | 49 names: `CM_Baremetal` (546), `cm_baremetal` (54), `mycube` (39), `CM_Bright` (39)... |
| `blending` | 594 | 0, 4, 590 | `additive` (420), `punchthrough` (168), `default` (3), `addititive` (3) |
| `clamp` | 468 | 0, 0, 468 | `3` |
| `downsamplemin` | 464 | 0, 2, 462 | `0` |
| `isbumpmap` | 443 | 0, 17, 426 | `1` |
| `bumpmapscaling` | 416 | 0, 17, 399 | 22 numbers: `1` (150), `2` (87), `0.125` (36), `0.5` (31)... |
| `bumpmaptexture` | 360 | 0, 0, 360 | 86 names: `LTS_Bwall04B` (21), `Twilek_M01b` (18)... |
| `bumpyshinytexture` | 326 | 0, 5, 321 | 43 names: `CM_SpecMap` (33), `CM_m17ac` (24)... |
| `cube` | 189 | 0, 0, 189 | `1` |
| `proceduretype` | 178 | 0, 18, 160 | `cycle` (137), `arturo` (21), `water` (18), `ringtexdistort` (1), `random` (1) |
| `numx` | 137 | 0, 16, 121 | `2` (56), `1` (39), `4` (28), `8` (14) |
| `numy` | 137 | 0, 16, 121 | `2` (56), `16` (36), `4` (31), `8` (14) |
| `fps` | 137 | 0, 16, 121 | `16` (67), `12`, `30`, `15`, `32`, `8`, `20`, `10` |
| `decal` | 126 | 0, 2, 124 | `1` (117), `0` (9) |
| `isdiffusebumpmap` | 105 | 0, 0, 105 | `1` |
| `isspecularbumpmap` | 105 | 0, 0, 105 | `1` (102), `0` (3) |
| `wateralpha` | 66 | 0, 0, 66 | 11 numbers, 0.2 to 1 |
| `distort` | 39 | 0, 0, 39 | `2`, `1`, `4`, `0.1` |
| `distortionamplitude` | 39 | 0, 0, 39 | `20`, `4`, `0.2`, `1`, `10`, `2` |
| `speed` | 39 | 0, 0, 39 | 9 numbers, 0.7 to 100 |
| `defaultwidth` | 38 | 0, 2, 36 | `32` (35), `16` (3) |
| `defaultheight` | 38 | 0, 2, 36 | `32` (23), `14` (12), `16` (3) |
| `channeltranslate` | 37 | 0, 1, 36 | `4` (34), `1` (3), then that many lines |
| `channelscale` | 34 | 0, 1, 33 | `4` (31), `1` (3), then that many lines |
| `arturowidth`, `arturoheight` | 27 each | 0, 0, 27 | `32`, `16`, `15`, `64`; the two alike in each text |
| `bumpmapscale` | 24 | 0, 0, 24 | `1`, `1.3`, `1.2` |
| `filter` | 18 | 0, 1, 17 | `0` (17), `1` (1) |
| `numchars` | 18 | 0, 0, 18 | `256` (13), `255` (4), `127` (1) |
| `fontheight`, `baselineheight`, `texturewidth` | 18 each | 0, 0, 18 | Numbers ([Fonts](#fonts)) |
| `spacingR`, `spacingB` | 18 each | 0, 0, 18 | `0.000000`, and `0.020000` once for `spacingR` |
| `upperleftcoords`, `lowerrightcoords` | 18 each | 0, 0, 18 | As `numchars`, then that many lines |
| `caretindent` | 12 | 0, 0, 12 | `-0.010000` |
| `specularcolor` | 9 | 0, 0, 9 | Three numbers: `.5 .5 .5` (6), `.1 .1 .1` (3) |
| `waterwidth`, `waterheight` | 6 each | 0, 0, 6 | `32` |
| `alphamean` | 3 | 0, 0, 3 | `0.01` |
| `type` | 3 | 0, 0, 3 | `0` |
| `compress texture`, `compresstexure` | 1 each | 0, 0, 1 | `0`: misspellings, both on DXT5 fonts |

The lightmaps' TXI files are of two kinds only: `islightmap 1`,
`compresstexture 0`, `mipmap 0`, `downsamplemax 0` in 5,474, and
`mipmap 0`, `downsamplemax 0` in the other 112.

### Fonts

18 TPC texts, all in the interface's pack, are fonts' glyph tables:
`dialogfont10x10`, `10x10a`, `10x10b`, `12x16`, `16x16`, `16x16a`,
`16x16b` and `32x32`, and `fnt_console`, `fnt_credits`, `fnt_creditsa`,
`fnt_creditsb`, `fnt_d10x10b`, `fnt_d16x16`, `fnt_d16x16a`,
`fnt_d16x16b`, `fnt_dialog16x16` and `fnt_galahad14`. 7 are DXT5 and 11
raw RGBA, 128 to 512 pixels square, each with one level. Each text runs:

| Keyword | What the files show |
|---|---|
| `mipmap 0`, `filter 0`, `compresstexture 0`, `downsamplemax 0`, `downsamplemin 0` | The texture's settings; `filter` in 15 of the 18, `compresstexture` (or a misspelling) in 13 |
| `numchars` | The number of characters: 256, 255 or 127 |
| `fontheight` | Every glyph's height in pixels, / 100 (the empty ones aside): so in all 18 |
| `baselineheight` | 0.08 to 0.21, no more than `fontheight` |
| `texturewidth` | The texture's width in pixels, / 100: so in all 18 |
| `spacingR`, `spacingB` | 0, but for `fnt_console`'s `spacingR` of 0.02 |
| `caretindent` | -0.01, in 12 |
| `upperleftcoords` n | n lines of x, y, 0: each character's top left corner |
| `lowerrightcoords` n | n lines of x, y, 0: its bottom right |

- The count after each block's keyword is `numchars`, in all 18, and
  each block has that many lines of three numbers.
- x and y are fractions of the texture, from 0 to 1 (two fonts reach
  1.001953); the third is 0 in every line. y is 1 at the top: in every
  pair, the top left's y is greater than the bottom right's, and its x
  less, but for four boxes with no width (characters 207 and 239 of
  `fnt_d10x10b` and `fnt_d16x16`); the first character's box starts at
  (0, 1) in 16 fonts.
- Widths vary from glyph to glyph, but for `fnt_console`'s, all 8 pixels;
  heights don't. 31 of `fnt_console`'s 127 are empty, both corners at
  (0, 0).

## Behaviour

### What the keywords match

What a keyword does in the game hasn't been traced in the program. What
the files show is which textures carry it:

- **`mipmap 0`**: every TPC whose text says it has one level (2,812).
  151 others have one level too, 115 of them animated sheets; the other
  six sheets have `mipmap 0`.
- **`downsamplemax 0`**: a world texture with it is the same size in all
  three world packs, and one without it is smaller in tpb and tpc: all
  570 with it, none of the 2,724 without
  ([the world packs](tpc.md#the-three-world-packs)). So it keeps a
  texture from being made smaller *(inferred)*.
- **`compresstexture 0`**: only on raw textures, 331 of the 1,714, on
  the uncompressed lightmap TGAs and on one of the water TGAs; no DXT
  texture has it spelt right. So
  it kept the texture from being compressed when the packs were made
  *(inferred)*.
- **`islightmap 1`**: 5,474 lightmaps, all but those of `m09zz_01a`,
  `m09zz_01b` and `m17mg_01c`, and 99
  raw RGBA textures in each world pack named like lightmaps
  (`3dgui_a00001`, `PLCaa_a00003`, `M50aa_01a_a000ap`), all with
  `compresstexture 0`, `mipmap 0` and `downsamplemax 0` (and `Type 0` in
  one).
- **`cube 1`**: all 189 cube maps, and nothing else
  ([cube maps](tpc.md#cube-maps)).
- **`proceduretype cycle` with `numx`, `numy` and `fps`**: the 121
  animated sheets in the packs, whose frames are `numx` across and
  `numy` down ([animated sheets](tpc.md#animated-sheets)), and 16 TXI
  files: the 14 water and acid TGAs' and two with no texture of their
  name. `fps` is frames a second *(guessed)*.
- **`envmaptexture`**: in each world pack, 338 textures name one; 320
  name a cube map, 15 a texture that isn't one, 3 nothing in the
  install. The texture reflects that cube map *(guessed)*.
- **`bumpyshinytexture`**: in each world pack, 107 name one; 103 name a
  cube map, 4 nothing.
- **`bumpmaptexture`**: in each world pack, 120 name one; 102 a TPC whose
  own text says `isbumpmap 1`, 17 one of 12 water and acid TGAs, 1
  nothing.
- **`isbumpmap 1`**: 142 textures in each world pack, all raw: 138 RGBA,
  4 grey. 35 of them also have `isdiffusebumpmap` and
  `isspecularbumpmap`, and no other texture has either.
- **`clamp 3`**: 156 textures in each world pack, 75 of them the
  `PFH*` heads whose copies in `Override/` have no text
  ([`Override/`](tpc.md#override)).
- **`blending`**: in each world pack, `additive` on 125 (88 DXT1, 31
  DXT5 of which one is misspelt `addititive`, 4 RGB, 2 RGBA),
  `punchthrough` on 56 (55 DXT5, 1 RGBA) and `default` on 1; in the
  interface's pack `additive` on 44.

## In Reluva

- `TXI` (`src/engines/odyssey/formats/txi.h`) reads a TXI file or the text
  after a TPC's pixels into lines of a keyword, its values and the lines
  of numbers that follow it. It never fails: a line that isn't a keyword
  is passed over. `find()` gives a keyword's line, the last of two, as
  which the program takes isn't traced *(guessed)*; `cube()`,
  `frames()` and `glyphs()` read a cube map, an animated sheet's frames
  and a font's boxes.
- The data viewer takes `envmaptexture` and `bumpyshinytexture` for an
  alpha that's a reflection's share, drawing the texture opaque and the
  cube map they name reflected over it, through `bumpmaptexture`'s
  normal map, `isbumpmap 1` making a TGA's heights into one, `wateralpha`
  under 1 water seen through by it
  ([drawing.md](../systems/drawing.md#in-reluva)), and `blending
  additive` for additive blending *(guessed)*. It plays a sheet of
  `proceduretype cycle` at its `fps`, each frame a texture of its own,
  left to right then down *(guessed)*. Its font page draws each
  font's sample text through its boxes, a character's code its box's
  index *(inferred)*: so drawn, `dialogfont10x10`'s sample reads as it
  should.
- `reluva-tool odyssey formats <game folder>` reads every TXI file and
  every TPC's text: 5,616 files, 33,114 keyword lines in them and the
  textures'.
- `odyssey.unit.textures` reads TXI texts: keywords in other case, a
  keyword twice, tabs and bare line feeds, a block of numbers ended by a
  word, a sheet's frames only with `proceduretype cycle`, and a font's
  boxes.

## Sources and checks

- **Where the facts come from:** the files alone; no published
  description of TXI was used.
- **How it was checked:** a throwaway reader over all 11,814 texts: the
  5,616 TXI files and the text after the last level of every TPC (where
  that starts is on [the TPC page](tpc.md#the-text-after-the-pixels)).
  It counted every keyword, its spellings and values, the characters and
  line endings, the lines of numbers and the blocks they belong to; it
  checked the fonts' blocks against `numchars` and the texture's size,
  measured each glyph's box in pixels, and matched the keywords against
  the textures' formats, levels, sizes in the three packs, and the names
  the texture keywords give.

## Open questions

- What most keywords do in the game: `blending`, `decal`, `clamp`,
  `envmaptexture` and `bumpyshinytexture`, the bump-map keywords, the
  `arturo` and `water` procedures and their numbers, `alphamean`,
  `type`, `speed`, `distort`. None has been traced in the program.
- Whether the program reads the misspelt keywords (`addititive`,
  `compress texture`, `compresstexure`), and whether it compares
  keywords without case.
- What `grassinfo`'s line means, and how the textures with no picture
  (`distortiontex`, `filmnoisetex`) are made.
- Which of a TPC's own text and a TXI file of its name wins: no texture
  has both, as `grass`, the one TPC with a TXI file of its name, has no
  text.
