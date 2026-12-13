# Evil Under the Sun: fonts

> **Status:** partial · **Code:** `src/engines/awe/ui/game_text.cpp`, `src/engines/awe/ui/dialogue_box.cpp`, `src/graphics/truetype.cpp` (family names) · **Checked against:** the code (`euts.exe`, `motoe.exe`), the English install's `text/fonts.txt` and fonts · **Confidence:** from the code unless marked

## Overview

`text/fonts.txt` is Orient Express's table: a font's name, size, style,
effect and use, then colours. What differs is how the fonts are found,
two more words in the style and effect columns, and a style of its own
for thoughts. The rest of the interface comes with phase 4.

## How it works

- **The files.** Orient Express adds its three fonts to Windows by name
  (`calist.ttf`, `arial.ttf`, `arialn.ttf`: `motoe.exe` `0x413883`);
  Evil Under the Sun adds every `.ttf` in `interface\fonts`
  (`0x41640a`). Windows then picks one by the table's name and style:
  `calisto mt` in `italic` is `CALISTI.TTF` (family Calisto MT, style
  Italic), `miwaza smart girl` the journal's `miwazasmartgirl.ttf`.
- **Style and effect.** `bold` and `italic` in the third column, `shadow`
  and `stroke` in the fourth, each found anywhere in the word
  (`0x4169bc` to `0x416a1d`). No row uses `stroke`.
- **Thoughts.** A line whose speaker has `ego` in it (`poirotego`,
  `hastingsego`: 956 lines) is drawn in the table's thirteenth style,
  `ego dialogue` (`calisto mt`, 13, italic), not `dialogue`
  (`0x43ae13`). Its width and rows are measured in that style when the
  table is read (`0x43ae3e`; past 944 pixels, broken into rows at
  `0x43ae5b`), and the line is centred in the box by them (`0x43e5dc`).

## In Reluva

- The TrueType reader gives a font's family and style names (its name
  table's, as Windows reads them), and `GameFonts` picks among
  `interface/fonts` by them, then by Orient Express's three names.
- The dialogue box draws a line in `ego dialogue` when its speaker has
  `ego` in it and the table has that style, and counts its rows in it.
- Not yet: `stroke`; Windows' slanting of a font with no italic face
  (none is needed here).

## Sources and checks

- The code at the addresses above; the fonts' name tables read with a
  script; the speakers counted in the install's tables.
