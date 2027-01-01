# Director: its own palettes

> **Status:** partial · **Code:** `src/engines/director/formats/palette.cpp` · **Checked on:** the player of Director 6 in Battlegammon · **Confidence:** confirmed unless marked

## Overview

A bitmap of 8 bits a pixel names its palette
([cast-members.md](cast-members.md#bitmaps)). A number below 0 is one of
the palettes that come with Director: they are in the player, not in the
movie. Battlegammon's 96 pictures of 8 bits use two of them.

## Layout

### Where they are

The player's `.exe` holds resources in the Macintosh's form, in a
resource fork kept whole near the program's end. A palette is one of type
`SYUT`, 2,056 bytes: a colour table as the Macintosh has them, 8 bytes,
then 256 entries of 8 bytes: a number, and red, green and blue in 2 bytes
each.

| Resource | Name | A bitmap's number for it |
|---|---|---|
| 81 | Rainbow | |
| 82 | Grayscale | |
| 83 | Pastels | |
| 84 | Vivid | |
| 85 | NTSC | |
| 86 | Metallic | |
| 181 | System - Win8 4.0 | -100 |
| 182 | System - Win8 5.0 | -101 |

The two numbers are turned into resources by the player's function at
0x4b9890. The Macintosh's own system palette isn't a resource: the player
makes it (0x429f2f). No file read uses it or the six without a number
here.

A score's palette is given by a number one lower than a bitmap's: -102 for
"System - Win8 5.0" *(inferred)*.

### The order of the colours

Colour 0 is white and 255 black, as on the Macintosh. Windows has them
the other way round, so the player takes a colour's place in Windows'
palette from the other end (0x42a7fa).

### The two Windows palettes

Each has, in this order:

| Colours | What |
|---|---|
| 0 to 9 | the last ten of Windows' own 20, backwards |
| 10 to 19 | ten in no order |
| 20 to 211 | the cube of six steps of red, green and blue (0, 51... 255), from its pale end; of the brightest red, only the part with a green of 102 or less |
| 212 to 238 | reds, greens and blues between those steps, nine of each |
| 239 to 245 | seven in no order |
| 246 to 255 | the first ten of Windows' own, backwards |

The cube leaves out Windows' own colours. Where another of its colours, or
of the reds, is among the first 20 already, one 8 off is in its place. Version 4.0 differs from 5.0 in seven colours: its six
dark ones have 191 where 5.0 has 128, and colour 246 is `a4c8f0`, not
`a6c8f0`.

## In Reluva

`builtInPalette` (`src/engines/director/formats/palette.cpp`) makes the
two by the rule above, so none of the player's tables is in Reluva.
A picture in any other palette isn't drawn, and `reluva-tool director
check` names it.

## Sources and checks

- **Where the facts come from:** `Battlegammon.exe`, the player
  ([REVERSE_ENGINEERING.md](../games/battlegammon/REVERSE_ENGINEERING.md#sources)).
  Addresses are in it.
- **How it was checked:** all 512 colours made by the rule are the ones in
  the player's two tables. The game's buttons, drawn with them, look
  right.

## Open questions

- The numbers of the other six, and of the Macintosh's.
