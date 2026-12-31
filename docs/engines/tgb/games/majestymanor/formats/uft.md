# The Haunting of Majesty Manor: fonts (`.uft`)

> **Status:** decoded · **Code:** `src/engines/tgb/formats/font.cpp` · **Checked on:** the CD release's 21 files, every one read to its end · **Confidence:** layout confirmed, fields inferred unless marked

## Overview

Letters already drawn, kept so that a font needn't be on the player's
computer. All are in `common/data/fonts/`, one for each font and size, and
named for them: `Arial 14 (ansi).uft` (0x44f8fb makes the name).

| Font | Sizes |
|---|---|
| Arial | 12, 14, 15, 16, 18, 22, 24, 36 |
| Arial Bold | 14, 20 |
| Lucida Console | 4, 6, 8, 12, 14, 16, 18, 24 |
| Grumble | 36 |
| RulyRG | 36, 48 |

**A font holds only some letters.** Each has those that were drawn while
the game was made: `RulyRG 48` has 22, `Grumble 36` has 33. Lucida
Console 4, 6 and 8 have only a space.

## Layout

| Size | Field |
|---|---|
| u32 | Version, 3 |
| u8, then as many bytes | The font's name |
| u32 | Its size, as in the file's name |
| u32 | 0 in every file: the character set |
| u32 | A line's height |
| u32 | From the line's top to the letters' foot |
| u32 | The height above the foot. The same as the one before |
| u32 | The depth below the foot |
| u32 | Letters, how many, then each letter's record |
| u32 | Pictures, how many: 1 in every file |
| (varies) | The pictures, each a PNG file of 256 x 256, 8-bit grey |
| 2 x u32 | Where the next letter would go in the last picture |
| u32 | 0 in every file: which picture that is |
| u32 | The first character in the map |
| u32 | The last character in the map |
| u32, then as many bytes | The map, packed with zlib |

### A letter

30 bytes each:

| Offset | Size | Field |
|---|---|---|
| 0 | i16 | Which picture it's in |
| 2 | 2 x u32 | Where it is in the picture: across, down |
| 10 | 2 x u32 | Its size: across, down |
| 18 | i32 | Where it's drawn, across from the pen |
| 22 | i32 | Where it's drawn, up from the letters' foot |
| 26 | u32 | How far the pen moves on |

### The map

For each character from the first to the last, an i32 with its **highest
byte first**, unlike the rest of the file: the number of its letter, or
-1 if the font hasn't got it.

## In Reluva

`Font` reads a file, and refuses one with a letter outside its picture.
The data viewer's fonts page shows every letter of each font, on the line
of the letters' foot. `Painter` draws text with them
([interface.md](../systems/interface.md#text)). A letter that a font hasn't
got comes from the nearest font that has it.

## Sources and checks

- **Where the facts come from:** the files, compared.
- **How it was checked:** Reluva reads all 21 to the last byte.
  Every letter is inside its picture, and every map names each of its
  font's letters once.

## Open questions

- **Letters a font hasn't got.** The original draws them from the
  computer's fonts *(inferred)*. A player's name could need one.
