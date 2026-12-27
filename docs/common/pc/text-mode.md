# Text mode and the CP437 fonts

## What it is

The VGA's text modes as a DOS game sees them: characters and their
attributes at B8000h, drawn by the card from its character generator in
the IBM PC's code page 437, with a blinking cursor. The picture is in
`pc::Vga`'s `frame()` ([the VGA](vga.md)); the fonts are
`pc::cp437Font` (`src/emulation/pc/cp437_font.cpp`), which the VGA loads
at each text mode and [the BIOS](../dos/bios.md) puts in its ROM. It's
item D13 of the [expansion plan](../../expansion-plan.md#d-dos-games).

## What Reluva supports

- **Modes 0 to 3 and 7**: 80 by 25 (2 and 3) or 40 by 25 (0 and 1) in
  9-dot cells on 400 lines, 720 or 360 by 400; mode 7 from B0000h, its
  attributes as shades of grey. The CRTC's registers shape the screen:
  the cell's height (09h), the columns (01h), the lines shown (12h), the
  start address (0Ch, 0Dh) and the offset (13h), so a program's 8-line
  cells make 50 rows. Eight-dot cells when the sequencer's clocking
  mode says.
- **Attributes**: the low four bits the foreground, the high four the
  background, through the attribute controller's 16 palette entries,
  its mode control's bit 7 and colour select, to the DAC. With the mode
  control's bit 3 (the BIOS's setting) the top bit blinks the
  character instead of brightening its background.
- **The ninth dot**: the eighth's again for C0h to DFh, the line
  characters, with the mode control's bit 2, so lines run on into the
  next cell; the background for the others *(published)*.
- **The cursor** at CRTC 0Eh and 0Fh, on the cell's lines 0Ah to 0Bh
  (none with 0Ah's bit 5, or a start past the end), in its cell's
  foreground colour.
- **Blinking at the VGA's rates**, counted in frames: the cursor every
  8, the blinking characters every 16, so every 16 and 32 frames
  round *(published)*. Frames are the machine's, so a picture is the
  same on every run.
- **The colours**: a text mode puts the EGA's 64 colours in the DAC's
  first 64 as the VGA BIOS does, at two thirds and one third of each of
  red, green and blue, so colour 6 is brown through the palette's 14h
  *(published)*. The machine starts in mode 3 with them, its screen
  blank, grey on black.
- **The fonts**, 8 dots wide and 16, 14 or 8 high, with the 256
  characters as IBM's code page 437 has them, the symbols below 20h and
  7Fh's house included.
  - The letters, digits, accented letters, Greek and mathematical
    symbols, and the symbols below 20h are GNU Unifont's (16 rows), with
    its two top rows left out for 14, and its rows merged in pairs for
    8, Reluva's own cut: [Unifont](../../../third_party/unifont/README.md),
    by `tools/unifont-cp437.py`.
  - B0h to DFh are drawn by Reluva in each height: the three shades in
    patterns that tile; the blocks; and the box-drawing characters' 40
    single and double lines, at dot 3 and row height / 2 − 1, a double
    line a dot either side, joined at corners and crossings so they
    meet the lines of the cells beside them.
- **The BIOS**: its fonts (11h: a program's, or the ROM's 8 by 14, 8 by
  8 or 8 by 16, and with 11h-14h the rows made the font's), where they
  are (1130h), the cursor's shape and place in the CRTC, the page's
  start, and DOS's console written on the screen: on
  [the BIOS's page](../dos/bios.md).

## What it leaves out

- **The character generator's other blocks**: only the first is drawn;
  the attribute's bit 3 can't choose a second font (1103h is taken).
- **A font written into plane 2** by the program itself, through the
  sequencer's and graphics controller's registers: the BIOS's 11h is
  the way in. The planes are reached only in graphics modes
  ([the VGA](vga.md)), and the font is the card's own, apart from them.
- **Mode 7's underline** and its high intensity as the MDA showed them;
  its CRTC at 3B4h, which isn't mapped.
- **The cursor's skew, the underline location, horizontal panning,
  the line compare's split screen, and 200- and 350-line text modes**:
  every text mode is on 400 lines.
- **The 9-dot alternate fonts** (1130h's 5 and 7 point at an empty
  list) and the graphics modes' text: 8 by 8 fonts for them are in the
  ROM, but nothing draws characters in a graphics mode.

## How it works

The VGA's character generator holds 256 characters of 32 bytes, as plane
2's first block does: a mode set fills it with the 8 by 16 font, and
11h's functions load others into it. A frame reads each cell's character
and attribute from memory, wrapping at 32K, and draws its rows from the
character generator, the CRTC's cell height of them.

The box-drawing characters are made from their four arms, up, down, left
and right, each none, single or double, as Unicode names them. Each arm
is one or two rails from its edge towards the middle; where a rail stops
makes the joins. A double arm's rail beside a double arm across stops at
that arm's near rail, making the inner corners of ╔ and ╬; a rail with
the arm opposite runs through; a single line meeting a double one that
runs across stops at its near rail, as ╟'s; any other turns at the far
rail of the lines across, making the outer corners.

## Sources and checks

- **Where the facts come from:** IBM's *Video Graphics Array* technical
  reference: the attribute byte, the attribute controller's mode control
  (blink, line graphics, palette bits), the ninth dot, the cursor's
  registers and the blink rates, the EGA palette. Unicode's mapping of
  code page 437 (Python's `cp437` codec) and IBM's character set for the
  symbols below 20h. Ralf Brown's Interrupt List for 10h's 11h.
- **Where the glyphs come from:** GNU Unifont 15.1.01, GPL 2 or later,
  from Debian's `fonts-unifont`; Reluva's own code for B0h-DFh.
- **Confidence:** published for the card; the fonts' cut and drawn characters Reluva's own,
  not IBM's.

`common.unit.vga`'s "text" case: a character's dots from the font in
yellow on blue, the EGA's colours and brown, the ninth dot of ─ but not
│, the cursor on its lines and moved, the blink of the cursor and of a
character, the background's high bit without blink, a program's font,
8-line cells, 40 columns and mode 7. Its "font" case: each height's 256
characters, Unifont's letters, and the box-drawing characters' rails
from edge to edge and their corners. `common.unit.dos_machine`'s "text"
case runs a program: DOS's 09h written at B8000h with its tab and the
cursor after it, 1130h's 8 by 16 and 8 by 14 fonts in the ROM, and
1112h's 8 by 8 font, 50 rows and the CRTC's cell.

## Used by

- [The VGA](vga.md): its text modes' picture.
- [The BIOS](../dos/bios.md): its ROM fonts, 11h, the cursor.
- [The DOS machine](../dos/machine.md): DOS's console on the screen.
