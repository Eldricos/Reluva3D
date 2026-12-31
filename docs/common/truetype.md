# TrueType fonts and their hinting

## What it is

The games' own `.ttf` files (And Then There Were None's `innswfte.ttf`,
`rulyrrg_.ttf`, `arial.ttf` and `arialn.ttf`; Orient Express's) as Windows
draws them. A TrueType font carries programs as well as outlines: a font
program (`fpgm`) that defines functions, a control value program (`prep`)
run at each size, and each glyph's own instructions. Windows runs them to
fit the outline to the pixel grid before it fills it ("hinting"), so a
stem lands on whole pixels and comes out solid, at a whole number of
pixels to the em. Unhinted, as stb_truetype draws them, the same strokes
fall between pixels and come out thin and grey.

## What Reluva supports

`graphics/truetype.cpp` draws the text: stb_truetype (`third_party/stb`)
reads the font and fills the outlines. A font with programs is hinted
first by `graphics/truetype_hinting.cpp` (`ttf::Hinter`), Reluva's own
interpreter of the TrueType instructions, written from the specification:
Apple's TrueType Reference Manual and Microsoft's OpenType pages on `glyf`
and the instruction set. Then:

- **The size** is the nearest whole number of pixels to the em to the one
  asked for, as Windows scales a hinted font.
- **The outline** is the hinted points (in 64ths of a pixel), the glyph's
  origin at its first phantom point; its **advance** the hinted distance
  between the two phantom points, in whole pixels.
- **The coverage** is raised to 1/2.2 before it's blended: Windows'
  smoothed text is heavier than the share of each pixel the outline
  covers *(seen, not traced)*: below.
- **A character's picture** (`Font::shape`) is that share itself, not
  raised, for a program that draws its own text.
- **Unsmoothed** (`Font::drawUnsmoothed`), for GDI's text: a pixel is drawn
  whole if the outline covers half of it. Windows' own rule, whether the
  pixel's centre is inside, with strokes that fall between centres mended,
  can differ along an edge *(published)*.

The interpreter has the whole instruction set but for the variation
instructions (GETVARIATION, GETDATA), which no font of the time has. It
answers GETINFO as Windows' rasterizer of the time: version 35, drawing
in grey levels. Each glyph starts with the projection, freedom and dual
vectors on the x axis, the rest of the graphics state as the control
value program left it. A program that fails leaves the glyph as scaled,
as the rasterizer does. Composite glyphs have their parts hinted on their
own, placed (their offsets rounded to the grid where they ask), then their
own program run.

All of it is in whole numbers, as the specification has it: distances in
26.6 fixed point, the vectors unit vectors in 2.14 (made from a line's
direction with a whole-number square root), products and quotients in
64 bits, rounded half away from zero; a font unit is scaled to the size
as `units * ppem * 64 / unitsPerEm`, rounded. The smoothing's table is
written out, its 256 values. So the same font draws the same pixels on
every platform: the only other sums, in stb_truetype's filling and the
sizes, are single-precision `+ - * /`, square roots and floors, which
IEEE 754 fixes to the bit (fused multiply-adds are off,
`CMakeLists.txt`).

## Built-in typefaces

Many games draw text in a typeface that came with Windows and can't be
given away. `loadStandardFont` (`src/graphics/standard_fonts.h`) loads a
free one with the same widths:

| Windows' | Reluva's | From |
| --- | --- | --- |
| Arial, regular and bold | Liberation Sans | `third_party/liberation/` |
| Times New Roman | Liberation Serif | `third_party/liberation/` |
| MS Gothic (`ＭＳ ゴシック`), Japanese | BIZ UDGothic | downloaded by the build (`third_party/bizud_gothic/README.md`) |

The build writes them into the program (`cmake/EmbedFiles.cmake`), so text
looks the same on every platform.

BIZ UDGothic is laid out as MS Gothic is: a half-width letter is half an em
wide, a full-width one a whole em, and a line, from ascent to descent, is
exactly an em high. It has every character of code page 932 but the ones
left for a program's own use (U+E000 to U+F8FF). Its strokes are heavier
and its shapes its own, and it has none of the bitmaps that MS Gothic has
for small sizes, so its text takes the same room but doesn't look the same.

## Sources and checks

- **Against FreeType**, as a black box: a program using the system's
  FreeType library (its version 35 interpreter, the one that follows the
  Windows rasterizer of the time) and Reluva's interpreter each hinted
  every glyph of the four fonts above at every size from 8 to 40 pixels
  to the em, and their points were compared: 90,156 glyphs. They agree
  to within an eighth of a pixel on all but 1,119, and on all but 40
  advances. By font: Arial (1,674 glyphs) 16 to 46 a size; Arial Narrow
  (658) 1 to 8; Industrial (232) 0 to 10; RulyRG (168) 0 to 4 but at 24
  pixels, 47, where a control value falls on exactly half a pixel. Most
  of those are a pixel and a half apart or less; the ones further are seventeen of
  Arial's combining accents and private-use marks (U+0300, U+0301,
  U+0323, U+F01D to U+F02B: none in the games' text) at every size, and
  four of Industrial's and Arial Narrow's at a few. FreeType's source
  wasn't read. Moving the
  arithmetic from doubles to whole numbers moved 496 of the glyphs by a
  64th or two and left these counts as they were, and the options
  screen's text pixel for pixel the same.
- **Against the original game**: And Then There Were None's options screen
  in a screenshot of the original, its labels (`innswfte.ttf` at 18) in
  the same places, the same width, solid where the original's are. The
  text's pixels differed from the original's by 59 grey levels on average
  unhinted, 9 hinted, and 6 with the coverage at 1/2.2: the best of
  powers from 1/1.8 to 1/3.0 (1/2.0 to 1/2.4 all within 0.1 of it). Drawn
  black and white instead (no smoothing) it was 9.3. The dialogue's lines
  (Arial Narrow) against gameplay footage: the same widths, to a pixel.
- **The unit tests** (`common.unit.truetype`) build a font of their own:
  a stem rounded to the grid by MDAP and MIRP and the rest moved with it by
  IUP, control values changed by the control value program through a
  function, IF and ELSE on the size, and LOOPCALL; a DELTAP at one size;
  and a point shifted along a vector set to (3, 4), its 2.14 values.

- **The built-in typefaces** (`common.unit.standard_fonts`): the width of a
  letter of each, BIZ UDGothic's half and whole ems at four sizes, and a
  glyph in it for every character of [code page 932](code-pages.md).

- **Confidence:** published (the specification) for the instructions,
  confirmed against FreeType's interpreter and the original's screen;
  the smoothing's 1/2.2 seen, not traced.

## Used by

- **The launcher** (`src/gui/launcher_fonts.cpp`), for the characters its
  own font lacks: Japanese titles, messages and paths. Dear ImGui draws
  them from the font's file, unhinted (`gui.unit.fonts`).
- **A Japanese PC's GDI** in the x86 emulator, in the stand-in for MS Gothic
  ([x86/windows.md](x86/windows.md#a-japanese-pc-setlanguage)).
- **`ishell`**: The Crystal Key's fields, in the built-in typefaces
  ([drawing.md](../engines/ishell/games/crystalkey/systems/drawing.md#text)).
- **`awe`**: both games' text: the dialogue, the interface, the menus
  ([../engines/awe/games/attwn/systems/interface.md](../engines/awe/games/attwn/systems/interface.md)).
