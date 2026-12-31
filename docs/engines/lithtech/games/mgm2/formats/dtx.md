# Mini Golf Master 2: textures (`.DTX`)

> **Status:** partial · **Code:** `src/engines/lithtech/formats/texture.cpp` · **Checked on:** the English release, all 1,214 · **Confidence:** confirmed unless marked

## Overview

A picture of 256 colours in four sizes, each half the one before, for the
ground, the walls, the sky and the models' skins. 132 of them have a
see-through part as well.

## Layout

Little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | 0 |
| 4 | 4 | Version: -3 |
| 8 | 2 | Width |
| 10 | 2 | Height |
| 12 | 4 | How many sizes: 4 |
| 16 | 2 | Kind: 8, with 2 added when it has a see-through part |
| 18 | 2 | Not known |
| 20 | 4 | Flags; not known. 0, or one or more of 1, 2, 4, 8, 0x10, 0x40, 0x80, 0x200, 0x800, 0x1000, 0x2000 and 0x8000 |
| 24 | 140 | Not known; what the editor left, in part text |
| 164 | 8 | Not known |
| 172 | 1,024 | The palette: 256 colours of 4 bytes, alpha, red, green, blue |
| 1,196 | | The pixels of each size, the largest first: a byte each, by rows from the top |
| after them | | With a see-through part: 4 bits for each pixel of each size, 0 clear to 15 solid |

Of the two pixels in a see-through byte, the left is in the low 4 bits. The
file ends there.

The palette's own alpha isn't used: every texture is drawn right without
it *(inferred)*.

## In Reluva

- `readTexture` (`formats/texture.cpp`) gives the four sizes in RGBA. It
  refuses a file of any other length than its sizes ask for.
- **Data viewer:** the Pictures page; S shows the four sizes, A the colours
  without the see-through. Holes and Models draw with them.
- `reluva-tool lithtech textures <archive>` reads every one.

## Sources and checks

- **Where the facts come from:** the files, compared with each other.
- **How it was checked:** all 1,214 read, their lengths exact. The order of
  the colours is from drawing them: the grass is green and the sky blue, as
  in the game. The order of the see-through pixels is from their edges: the
  low half first is the smoother in the 50 where they differ by enough to
  tell, and in none the other.

## Open questions

- The flags, and the header's other bytes.
- Whether the palette's alpha does anything.
