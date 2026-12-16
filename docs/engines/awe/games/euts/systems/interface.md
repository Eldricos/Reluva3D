# Evil Under the Sun: fonts and cursors

> **Status:** partial · **Code:** `src/engines/awe/ui/game_text.cpp`, `src/engines/awe/ui/dialogue_box.cpp`, `src/graphics/truetype.cpp` (family names) · **Checked against:** the code (`euts.exe`, `motoe.exe`), the English install's `text/fonts.txt` and fonts · **Confidence:** from the code unless marked

## Overview

`text/fonts.txt` is Orient Express's table: a font's name, size, style,
effect and use, then colours. What differs is how the fonts are found,
two more words in the style and effect columns, and a style of its own
for thoughts. Its cursors are Orient Express's, with two more and the
empty ring beside the plain arrow.

## How it works

- **The files.** Orient Express adds its three fonts to Windows by name
  (`calist.ttf`, `arial.ttf`, `arialn.ttf`: `motoe.exe` `0x413883`);
  Evil Under the Sun adds every `.ttf` in `interface\fonts`
  (`0x41640a`). Windows then picks one by the table's name and style:
  `calisto mt` in `italic` is `CALISTI.TTF` (family Calisto MT, style
  Italic), `miwaza smart girl` the journal's `miwazasmartgirl.ttf`.
- **Style and effect.** `bold` and `italic` in the third column, `shadow`
  and `stroke` in the fourth, each found anywhere in the word
  (`0x4169bc` to `0x416a1d`). No row uses `stroke`, in this game or the
  other two.
- **A bold with no bold face.** The fonts go through the D3DX font code
  linked in, which asks GDI (`CreateFontIndirectW` at `0x443d10`). The
  journal's headings are `miwaza smart girl` in bold, and the font has no
  bold face, so Windows makes one: each character a pixel wider than the
  face's own advance. The longplay's notebook (act 1, 736 s) shows it.
  The bold "Documents" is 90 pixels of ink. Its regular advance is 86 and
  a pixel more per character gives 95. The regular headings beside it are
  3 to 8 pixels narrower in ink than their advance ("Suspects" 71 to 76,
  "Stopwatch Timings" 144 to 149). Orient Express's journal headings, in
  `calisto mt` bold with no bold face installed, are made the same way.
  *(inferred)*
- **Thoughts.** A line whose speaker has `ego` in it (`poirotego`,
  `hastingsego`: 956 lines) is drawn in the table's thirteenth style,
  `ego dialogue` (`calisto mt`, 13, italic), not `dialogue`
  (`0x43ae13`). Its width and rows are measured in that style when the
  table is read (`0x43ae3e`; past 944 pixels, broken into rows at
  `0x43ae5b`), and the line is centred in the box by them (`0x43e5dc`).

- **Cursors** (`0x416baa`): 18 pictures, Orient Express's 16 with
  `cursorleft` and `cursorright` at 15 and 16 before `cursorempty` at 17;
  9 hotspots use each of the two. `cursorkeyhole` (9) is listed but not
  in the install.
- **The plain arrow** (`0x418630`): with no hotspot's cursor and nothing
  in hand, the empty ring is drawn beside it, as with an item in hand,
  unless the dialogue manager's flag at +0x20 is set: taken as a
  conversation going on. The longplay shows the ring away from hotspots
  (act 2's hallway, act 6's zodiac box) and the bare arrow with a line
  on screen. Orient Express draws the ring only with an item in hand.

## In Reluva

- The TrueType reader gives a font's family and style names (its name
  table's, as Windows reads them), and `GameFonts` picks among
  `interface/fonts` by them, then by Orient Express's three names.
- The dialogue box draws a line in `ego dialogue` when its speaker has
  `ego` in it and the table has that style, and counts its rows in it.
- `GameInfo::sideCursors`: the 18 cursors, and the ring beside the plain
  arrow out of a conversation.
- A bold with no bold face is drawn twice a pixel apart, and each
  character advances a pixel more (`TextStyle::spacing`).
- Not done because no game needs it: `stroke`, and Windows' made-up
  slant for a font with no italic face (the one italic asked for,
  `calisto mt`, has `CALISTI.TTF`).

## Sources and checks

- The code at the addresses above; the fonts' name tables read with a
  script; the speakers counted in the install's tables.
- The cursors counted in every scene with `awe ac2-dump`; the plain
  arrow's ring drawn with `awe page-shot` in act 3, as in the longplay.
- The headings' advances measured with the TrueType reader at 10 points;
  their ink measured in the longplay's frame, scaled to 1024 pixels.
