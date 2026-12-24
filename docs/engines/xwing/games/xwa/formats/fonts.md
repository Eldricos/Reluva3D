# X-Wing Alliance: fonts (`.ABP`, `.FNT`)

> **Status:** decoded · **Code:** `src/engines/xwing/formats/fonts.cpp` · **Checked on:** English 1.0, all 8 files · **Confidence:** confirmed unless marked

## Overview

Two kinds, all in the install's own folder: the front end's, with
smoothed edges (`TIMES10.ABP`, `TIMES12`, `TIMES15` and `TIMES20`), and
plain ones for flight *(inferred)* (`MICRO32.FNT`, `MICRO48`, `MICRO64`
and `SMALL`). A movie's subtitles name the first by their size
([movies.md](movies.md#subtitles)). Flight has letters in
`RESDATA/FONTS.DAT` as well ([dat.md](dat.md)).

## Layout

### `.ABP`

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | How long the glyphs are, in bytes |
| 4 | 1024 | Where each character's glyph is, from 1547: 4 bytes a character |
| 1028 | 256 | Each character's height |
| 1284 | 256 | Each character's width |
| 1540 | 4 | The font's size |
| 1544 | 3 | 1, 0, 1 |
| 1547 | | The glyphs |

A glyph is coded in rows as a compressed `.CBM`'s pixels
([cbm.md](cbm.md#compressed-rows)); its values, 0 to 31, are how much of
the pixel it covers. Every character of the 256 has a place in the
tables; one with no width has no glyph.

### `.FNT`

Glyph after glyph from character 32 to the file's end, each its width
and height (1 byte each) and its rows. A row is two numbers of the same
length, the ink and then a mask; the top bit is the leftmost pixel. They
are 4 bytes each in the `MICRO` fonts (224 characters, 5, 8 and 10 high)
and 1 byte each in `SMALL` (95 characters, 8 high). Nothing in a file
says which.

## In Reluva

`parseAbp` and `parseFnt` (`src/engines/xwing/formats/fonts.h`) both read
a `Font`; `parseFnt` takes the row length that fits the file to its end,
and leaves the mask out. The data viewer's Fonts page shows every glyph
and a line of text. `reluva-tool xwing formats <install>` reads them all.

## Sources and checks

- **Where the facts come from:** the files compared.
- **How it was checked:** all 8 read to their ends and looked at in the
  viewer. `xwing.unit.formats` reads one of each made in the test.

## Open questions

- What the mask of an `.FNT` is for: an outline or a cleared background.
- The last three bytes of an `.ABP`'s header.
