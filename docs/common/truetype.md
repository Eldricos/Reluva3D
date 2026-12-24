# TrueType fonts and their hinting

## What it is

The games' own `.ttf` files (And Then There Were None's `innswfte.ttf`,
`rulyrrg_.ttf`, `arial.ttf` and `arialn.ttf`; Orient Express's; Streets
of SimCity's `Hatten.ttf`) as Windows draws them. A TrueType font carries programs as well as outlines: a font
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

### For Windows' GDI

A Windows program's text through GDI (`CreateFontA`, `DrawTextA`) is
drawn by the same font as Windows' GDI draws it on a screen of 256
colours ([x86/windows.md](x86/windows.md#what-reluva-supports)):

- **Black and white** (`setSmoothing(false)`): a pixel is set where its
  centre is inside the outline, by the nonzero winding rule, the curves
  flattened into 16 lines each. Then **dropout control**, the
  specification's rule 3: along each row and each column of pixels'
  centres, a stretch inside the outline that holds no centre, with
  neither pixel beside it set, sets the one nearer its middle; so a
  stem or a stroke's end thinner than a pixel isn't lost (Liberation
  Sans' `$` at 13 and 14 pixels loses its stroke above and below the
  `S` without it). The font's own dropout settings (SCANCTRL,
  SCANTYPE) aren't asked: it's on at every size, stubs included.
- **The size** (`cellMetrics`): a negative height is the em's; a
  positive one a cell's, the largest em whose cell is no taller. The
  cell is the font's VDMX record for the size (its group for a 1:1
  screen, or the default), as the specification says VDMX supersedes
  the Windows ascent and descent *(published)*. Without VDMX it is
  what VDMX would hold: how far above and below the baseline the
  glyphs of Latin-1 (U+0020 to U+007E, U+00A0 to U+00FF) reach, hinted
  in black and white *(inferred)*: below.
- **The metrics** `GetTextMetricsA` gives: the cell's ascent and
  descent; internal leading, the cell less the em; external leading,
  `hhea`'s line gap less what the Windows ascent and descent hold of it
  beyond `hhea`'s; the average and widest advances, OS/2's and
  `hhea`'s, scaled. The family is the `name` table's (ID 1, Windows'
  record, US English first); bold is OS/2's weight class of 600 or more.

## Built-in typefaces

Many games draw text in a typeface that came with Windows and can't be
given away. `loadStandardFont` (`src/graphics/standard_fonts.h`) loads a
free one with the same widths, Liberation Sans for Arial and Liberation
Serif for Times New Roman (`third_party/liberation/`). The build writes
them into the program (`cmake/EmbedFiles.cmake`), so text looks the same
on every platform.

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
- **The sizes for GDI,** against Streets of SimCity's recordings and
  its font: measured as above, Hatten.ttf's glyphs give its own VDMX
  table's top and bottom at every size from 8 to 36 pixels to the em
  but one (12, its bottom a pixel lower). Liberation Sans measured so
  gives Arial the sizes the recordings show: of 14, 16 and 18 (bold),
  11, 13 and 15 pixels to the em, by the capitals' heights and the
  lines' widths; Arial's Windows ascent and descent scaled give 12, 14
  and 16 ([Streets' text](../engines/sparkal/games/streets/systems/playing.md#the-games-text)).
  How Windows sizes a font without VDMX isn't published; this rule is
  inferred from the two.
- **The unit tests** (`common.unit.truetype`) build a font of their own:
  a stem rounded to the grid by MDAP and MIRP and the rest moved with it by
  IUP, control values changed by the control value program through a
  function, IF and ELSE on the size, and LOOPCALL; a DELTAP at one size;
  and a point shifted along a vector set to (3, 4), its 2.14 values.
  Then a font of boxes (`tests/support/truetype_writer.h`), with a
  character map, Windows' metrics and name: its cell measured from its
  tallest glyph where the Windows metrics would say otherwise, and from
  VDMX where it has one; its family and bold; whole-pixel advances; a
  stem drawn in black and white, its pixels those whose centres are in
  it; and a bar thinner than a pixel kept by dropout control.

- **Confidence:** published (the specification) for the instructions,
  confirmed against FreeType's interpreter and the original's screen;
  the smoothing's 1/2.2 seen, not traced; GDI's sizes without VDMX
  inferred.

## Used by

- **`ishell`**: The Crystal Key's fields, in the built-in typefaces
  ([drawing.md](../engines/ishell/games/crystalkey/systems/drawing.md#text)).
- **`awe`**: both games' text: the dialogue, the interface, the menus
  ([../engines/awe/games/attwn/systems/interface.md](../engines/awe/games/attwn/systems/interface.md)).
- **The x86 emulator's GDI** (`src/emulation/x86/win32_gdi.cpp`), where an
  engine turns it on: **`sparkal`**, Streets of SimCity's menus and garage
  ([../engines/sparkal/games/streets/systems/playing.md](../engines/sparkal/games/streets/systems/playing.md#the-games-text)).
  The computer's own font files for a face a program names are found by
  `graphics/system_fonts.cpp`, which `awe` uses too.
