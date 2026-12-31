# StarCraft: fonts (`.fnt`)

> **Status:** partial · **Code:** none · **Checked on:** the running game, English 1.05, the 4 fonts it had loaded · **Confidence:** confirmed unless marked

## Overview

`font\` has eight. In the archive they're enciphered, with a value made
from the player's own CD key data
([files.md](files.md#the-players-own-data)). *(from the code)* Reluva leaves
them alone: how that is done isn't worked out or written down here, and
nothing reads the files. The game reads its own.

## Layout

This is a font as the running game has it in memory.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `FONT` |
| 4 | 1 | The first character |
| 5 | 1 | The last |
| 6 | 1 | The widest one's width |
| 7 | 1 | The tallest one's height |
| 8 | 4 each | Where each character is; 0 for one it hasn't |

Once loaded, those are addresses, made from offsets (0x4d3000).

### A character

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | Width |
| 1 | 1 | Height |
| 2 | 1 | x in its box |
| 3 | 1 | y in its box |
| 4 | | Pixels: a byte for each that's drawn, in rows. The high 5 bits are how many to skip before it, over the end of a row too, and the low 3 its colour |

A space is half as wide as the widest (0x4d5810). *(from the code)*

## In Reluva

Nothing reads them.

## Sources and checks

- **Where the facts come from:** the code that draws a character, in
  `StarCraft.exe`.
- **How it was checked:** the four fonts in the running game's memory, of
  10 by 13, 15 by 16, 17 by 19 and 25 by 19 pixels, have characters 32 to
  255, of which 223 are there. Each ends where the next starts, and none
  goes out of its box.
