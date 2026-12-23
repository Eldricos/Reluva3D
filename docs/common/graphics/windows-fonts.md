# Windows' bitmap and vector fonts (`.fnt`, `.fon`)

## What it is

The fonts Windows had before TrueType, and which games brought their own
of: System, MS Sans Serif, Courier as pictures, Roman, Script and Modern as
lines. An FNT file is a font at one size; a FON file is a
[16-bit library](../ne.md) with several as resources. Read and drawn by
`src/graphics/windows_font.cpp` (`WindowsFont`, `readWindowsFonts`).

## What Reluva supports

- Versions 1, 2 and 3 of the format, fixed and proportional.
- Drawing on CLUT8 and RGBA32 surfaces. Bitmap fonts are drawn at their own
  size, vector ones at any, their lines a pixel wide.

A font chosen for bold, italic or underline it doesn't have isn't changed
to fit. Version 3's fonts with colours or their own spacing, which no
Windows used, aren't told apart from others. Text is in the font's own
character set.

## The format

The header's numbers used are, by offset: version (0), size (2), type (66;
bit 0 a vector font, bit 2 one whose pictures aren't in the file), points
(68), ascent (74), leading inside and outside the cell (76, 78), italic,
underline, strike-out (80 to 82), weight (83), character set (85), width if
fixed (86), height (88), pitch and family (90), average and widest widths
(91, 93), first, last, default and break characters (95 to 98, the last two
counted from the first), the name's place (105) and the characters' (113).

The table of characters is at 118, or 148 in version 3, or 117 in version
1, which lacks the last byte of the header.

| Font | An entry |
|---|---|
| bitmap, versions 1 and 2 | the width, the place in the file (a word each) |
| bitmap, version 3 | the width, the place in 32 bits |
| vector, fixed | the strokes' place, from the characters' |
| vector, proportional | the same, then the width |

**A bitmap character** is stored in columns 8 pixels wide, each running
down the whole height a byte at a time, the leftmost pixel the highest bit.

**A vector character** is a list of moves, from the cell's top left: x and
y, signed bytes, or words if the font's height or greatest width is over
128. The most negative value, -128 or -32,768, before a move lifts the pen
for it. A character's strokes run up to where the next one's start.

## Sources and checks

- **Confidence:** published: Microsoft's
  [Font-File Format](https://jeffpar.github.io/kbarchive/kb/065/Q65123/)
  (Q65123), and for vector characters the Windows 3.1
  [Device Driver Adaptation Guide](https://fragglet.github.io/dos-help-files/ddag31qh.hlp/Font_File_Format.html).
- Version 1's table being at 117 *(inferred)*, from its header having one
  byte less. No version 1 font has been tried.
- **Checked** by `common.unit.windows_formats` on fonts built in the test,
  and by eye on the MS Sans Serif, Courier and System fonts that come with
  Wine. Vector fonts have only been checked on the test's.

## Used by

- [Metafiles](metafile.md), for text in a font they're given.
- [Windows for 16-bit programs](../x86/win16-windows.md), for fonts
  they bring.
