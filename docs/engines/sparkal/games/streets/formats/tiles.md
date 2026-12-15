# Streets of SimCity: SCURK's tile set (`TILES.DB`)

> **Status:** decoded · **Code:** `src/engines/sparkal/formats/tiles.cpp` · **Checked on:** the English 1.0 CD's, the same file as the install's · **Confidence:** confirmed unless marked

## Overview

`TILES.DB` (951,400 bytes, in the CD's `exe\` and in the installed
folder) holds the pictures SCURK, the city editor that comes with the
game, draws cities with: SimCity 2000's buildings and ground, seen from
above at an angle, 1,500 pictures in all. The game itself doesn't use
it: `Streets.exe` never names it, while `WINSCURK.EXE` opens
`%s\tiles.db` (the string at `0x498956`) *(seen, not traced)*. The
game draws its cities with its own models
([max.md](max.md)).

The pictures come in three sizes. Their numbers run 1 to 499 at the
smallest, and the same pictures twice as large are numbered 500 more,
and four times as large 1,000 more: number 256 is 8 pixels wide, 756 16
and 1256 32. Numbers 183 and 204, and so 683, 704, 1183 and 1204, are
each given to two pictures, so 1,494 numbers are used.

## Layout

All numbers are little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | How many pictures (1,500) |
| 2 | 10 each | A list: each picture's number (2 bytes), 4 bytes, its height (2) and its width (2) |
| | 4 each | Each picture's length in bytes |
| | | The pictures, one after the other, to the end of the file |

The 4 bytes after a picture's number differ from picture to picture with
no pattern found (0 in only 18): what was in memory when the file was
written, it may be *(guessed)*. Nothing has
been found to read them.

The height the list gives isn't always the picture's: in 1,090 of the
1,500 it's the number of rows the picture has, in the others 1 to 4
more, or 1 to 22 fewer *(seen, not traced)*. Every row fits within the
width. Reluva draws a picture by its rows.

### A picture

A picture is its rows, from the top, then an end mark. A row starts with
2 bytes, how many bytes follow and 1; then come runs of 2 bytes, a count
and a kind, filling that length:

| Kind | Meaning |
|---|---|
| 0 | Nothing (its count 0): a row with nothing drawn in it |
| 3 | Leave that many pixels as they are |
| 4 | That many pixels, palette indices, then a 0 if the count is odd, so the next run starts on an even byte |
| 2 | The end of the picture |

The end mark is 0 and 2, and stands either after the last row, as a row
header (856 of the pictures; one has it twice), or as the last run of the
last row, counted in its length (643). Pixels not drawn, to the left of
a row's runs or to the right of the last, are see-through.

### The palette

The pictures have none of their own. Drawn with the palette of
`WINSCURK.EXE`'s bitmap resource 125 (its picture of 640 by 480 at 256
colours), they look as they should: green grass, brown earth, blue
water, the buildings' bricks and glass. The models' palette, also of
256 colours, isn't the same *(inferred)*. Colour 0 is black; it isn't
drawn, as see-through pixels are skipped rather than given it.

## In Reluva

`TileSet` (`src/engines/sparkal/formats/tiles.cpp`) reads the file: each
picture's entry, and its rows unpacked into a picture as wide as the
list says and as tall as its rows, checking every row against the width
and every picture against its length and the file's. `readScurkPalette`
takes the palette from `WINSCURK.EXE`'s bitmap 125.

- **The data viewer's tiles page** shows the pictures in the file's
  order, twice their size, a screen of them at a time, the one picked
  framed and given below: its number, its size as listed, its rows and
  its 4 bytes not read.
- **`reluva-tool sparkal tiles <TILES.DB>`** gives each picture's place,
  number, size, rows and 4 unread bytes; given `WINSCURK.EXE` and a
  folder too, it writes each picture there as a PNG in its palette,
  colour 0 clear.

## Sources and checks

- **Where the facts come from:** the file itself, taken apart with a
  script; the palette found by drawing the pictures with each of the
  palettes on the CD; `WINSCURK.EXE`'s strings for who reads the file.
  Nothing of SCURK's code has been traced.
- **How it was checked:** all 1,500 pictures read to the file's last
  byte by `reluva-tool sparkal tiles`, written out and looked at;
  `sparkal.unit.tiles` reads tile sets built in the test, with both kinds
  of end mark and an empty row, and refuses damaged ones (bytes after
  the last picture, tables past the end, rows wider than the picture,
  unknown kinds of row and run, a picture without its end mark or past
  the file's end), and reads the palette from a program built in the
  test.

## Open questions

- What the 4 bytes after each number are, and why the listed height
  differs from the rows.
- Why two pictures share each of six numbers.
- Whether SCURK writes the file back, as an editor of tiles might.
