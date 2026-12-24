# X-Wing Alliance: the front end's pictures (`.CBM`)

> **Status:** decoded · **Code:** `src/engines/xwing/formats/pictures.cpp` · **Checked on:** English 1.0, all 230 files (767 frames) · **Confidence:** confirmed unless marked

## Overview

The front end's backgrounds, buttons and animations, in `FRONTRES/` and
its folders. A file is one or more frames, each with its own palette of
256 colours. The lists beside them name them, and what each is called
([text.md](text.md)).

## Layout

A header of 36 bytes, then the frames, one after the other to the file's
end:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | How many frames |
| 4 | 4 | 0 |
| 8 | 16 | The box all the frames are in: left, top, right, bottom |
| 24 | 12 | 0 |

### A frame

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Width |
| 4 | 4 | Height |
| 8 | 4 | 1 where the pixels are compressed, 0 where not |
| 12 | 4 | How long the pixels are, in bytes |
| 16 | 16 | Where it goes on the 640 by 480 screen: left, top, right, bottom |
| 32 | 4 | 0 |
| 36 | 1024 | The palette for a 16-bit screen: 4 bytes a colour, the low 2 of them 5, 6 and 5 bits |
| 1060 | 1024 | The palette again: red, green, blue and a spare byte |
| 2084 | | The pixels |

Pixels not compressed are a palette index each, row by row, and cover
the whole frame.

### Compressed rows

Each row is its length in bytes (4 bytes, themselves counted), then
codes, and an `0x80` that ends it:

| Code | What follows | What it does |
|---|---|---|
| `0x01` to `0x3f` | One index | That many pixels of it |
| `0x40` to `0x7f` | Nothing | `code - 0x40` pixels left clear |
| `0x80` | | The row ends |
| `0x81` to `0xff` | `code - 0x80` indices | Those pixels |

The codes of a row add up to its width exactly, in every file. The
`.ABP` fonts are coded the same way ([fonts.md](fonts.md)).

## In Reluva

`parseCbm` (`src/engines/xwing/formats/pictures.h`) reads a file's
frames, `readCodedRows` (`rows.h`) the compressed rows. The data viewer's
Pictures page shows each frame where it goes on the screen, with the two
`.BMP`s and the `.FLC` animations of the same folders. `reluva-tool xwing
formats <install> -only .cbm` reads them all.

## Sources and checks

- **Where the facts come from:** the files compared.
- **How it was checked:** all 230 read to their last byte, every row
  ending where its length says; pictures looked at in the viewer.
  `xwing.unit.formats` reads one made in the test.
