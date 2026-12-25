# Paganitzu: texts in the programs (`.001`, `.002`, `.018`)

> **Status:** decoded · **Code:** `src/engines/paganitzu/formats/program.cpp` · **Checked on:** all four releases · **Confidence:** confirmed unless marked

## Overview

A part's programs, such as `PAGA1.001` for Part 1's title and `PAGA1.002` for
its game, or `PAGA3.018` for Part 3's ending, hold a few of the lines they show,
rather than the [file of messages](messages.md). Reluva has none of them, so it
reads them from the player's copy.

## Layout

Each program is packed by [LZEXE](../../../common/lzexe.md). Unpacked, its data
has each string of BASIC's as its length and its address, two bytes each, and
then its characters. `PAGA1.003`, or `PAGA2.003` and `PAGA3.003` in the others,
is among the first. In both releases of Part 1 every text is as far from it.

### Part 1's game

| From `PAGA1.003` | Characters | The text | Where it's written, x and y |
|---|---|---|---|
| `0xea`, `0x118` | 29, 21 | Room 4's [hint](../systems/room-events.md#hints) | 87, 14; 123, 23 |
| `0x140`, `0x16c` | 27, 15 | Room 5's | 95, 14; 131, 23 |
| `0x322`, `0x350`, `0x37c` | 29, 28, 19 | The way out is shut | 82, 10, then 8 rows apart |
| `0x3a8`, `0x3d6`, `0x402` | 29, 27, 19 | Al's [hair](../systems/room-events.md#after-room-20-als-hair) | 85, 10, then 8 rows apart |
| `0x63c` | 11 | The pause's | 145, 10 |
| `0x678` | 12 | The points' heading, as a room ends | 144, 95 |
| `0x7b8` | 4 | Before a saved game's number, in the menu | |
| `0x80a` | 4 | After it, where there is one | |

All are white, 15 in EGA.

### Part 1's title

| From `PAGA1.003` | Characters | The text | Where it's written, x and y |
|---|---|---|---|
| `0x220` | 13 | Asks for Enter, under a page | 121, 199 |
| `0x6de` | 15 | Before the score, as a [name is typed](../systems/score-and-lives.md#the-high-scores) | 10, 118 |
| `0x696`, `0x6a8`, `0x6ba`, `0x6c8`, `0x6d4` | 13, 14, 10, 7, 5 | The names on the first table of high scores | [Its file](saves.md#high-scores) |

### Part 2's game

| From `PAGA2.003` | Characters | The text | Where it's written, x and y |
|---|---|---|---|
| `0xbc`, `0xf0`, `0x126`, `0x156`, `0x186`, `0x1bc` | 35, 37, 32, 31, 38, 36 | What an [amulet](../systems/al.md#part-2s-amulets) does, in yellow | 59, 13, then 8 rows apart |
| `0x35e`, `0x396`, `0x3ca`, `0x3fe`, `0x434` | 39, 36, 35, 38, 14 | Al's [dream](../systems/room-events.md#als-dream): what he dreamt | 60, 15, then 9 rows apart |
| `0x476`, `0x4aa`, `0x4dc`, `0x50e`, `0x542` | 35, 34, 34, 36, 31 | More of it | 62, 15, then 9 rows apart |
| `0x572`, `0x59e`, `0x5ca`, `0x5f8` | 28, 28, 30, 28 | And the last of it | 80, 19, then 9 rows apart |
| `0x62a` | 33 | The game goes on, in yellow | 75, 33 |
| `0x7b6`, `0x7e4`, `0x810` | 29, 28, 19 | The way out is shut, in yellow | 82, 10, then 8 rows apart |
| `0x9e6` | 77 | No text: how `DRAW` draws a small amulet, for the panel | |
| `0xb3e` | 11 | The pause's | 145, 10 |
| `0xb90` | 12 | The points' heading, as a room ends | 144, 95 |
| `0xdb0`, `0xe02` | 4, 4 | Before and after a saved game's number, in the menu | |

Those with no colour given are white.

### Part 2's title

| From `PAGA2.003` | Characters | The text | Where it's written, x and y |
|---|---|---|---|
| `0x230` | 13 | Asks for Enter, under a page | 121, 199 |
| `0x6b0` | 15 | Before the score, as a name is typed | 10, 118 |
| `0x668`, `0x67a`, `0x68c`, `0x69a`, `0x6a6` | 13, 14, 10, 7, 5 | The names on the first table of high scores | [Its file](saves.md#high-scores) |

### Part 3's game

| From `PAGA3.003` | Characters | The text | Where it's written, x and y |
|---|---|---|---|
| `0x2a4`, `0x300` | 42, 41 | No text: how `DRAW` draws a red ball and a blue one, for the panel | |
| `0x34a`, `0x380` | 38, 27 | The [sleeper](../systems/al.md#the-curse) wakes | 75, 29; 75, 38 |
| `0x3ac`, `0x3de` | 34, 24 | It means to punish Al | 73, 29; 73, 38 |
| `0x406`, `0x434` | 29, 26 | It curses him | 87, 29; 87, 38 |
| `0x45e`, `0x48e` | 32, 32 | With what | 77, 29; 77, 38 |
| `0x4be`, `0x4ee` | 32, 30 | It sends him off | 80, 29; 80, 38 |
| `0x51c` | 7 | It mutters | 91, 42 |
| `0x534`, `0x564`, `0x594` | 32, 31, 30 | The way out is shut | 76, 10, then 8 rows apart |
| `0x80c` | 11 | The pause's, in white | 145, 10 |
| `0x838` | 12 | The points' heading, as a room ends, in white | 144, 95 |
| `0x848` | 11 | The same for the other world, in white | 148, 95 |
| `0xaa4`, `0xaf6` | 4, 4 | Before and after a saved game's number, in the menu | |

Those with no colour given are cyan, 3 in EGA.

### Part 3's title

| From `PAGA3.003` | Characters | The text | Where it's written, x and y |
|---|---|---|---|
| `0x20e` | 13 | Asks for Enter, under a page | 121, 199 |
| `0x696` | 15 | Before the score, as a name is typed | 10, 118 |
| `0x64e`, `0x660`, `0x672`, `0x680`, `0x68c` | 13, 14, 10, 7, 5 | The names on the first table of high scores | [Its file](saves.md#high-scores) |

### Part 3's ending

| From `PAGA3.003` | Characters | The text | Where it's written, x and y |
|---|---|---|---|
| `0xd6` | 27 | A silence, in yellow | 85, 13 |
| `0xfe` | 32 | Another, in yellow | 66, 13 |
| `0x208` | 21 | A third, in yellow | 104, 13 |
| `0x1f8` | 11 | Al calls Maria, in white | 19, 98 |
| `0x818` | 16 | The god's scream, in light red | 200, 133 |

## In Reluva

`ProgramTexts`, `TitleTexts` and `EndingTexts` unpack a program, find that
file's name in it and take each text, if the length before it is the one it
should be and it's all letters and signs. A program with anything else there
gives none of them: the game plays without those words, and the log says so.

## Sources and checks

- **Where the facts come from:** each part's programs, where they write each
  text.
- **How it was checked:** the texts of 1.01 and 1.02 are the same. Each but the
  one on Al's hair and the last of the names was compared with the original's
  screen. Of Part 2's, those on amulets, the dream and the shut way
  out were; of Part 3's, those of the ending.

## Open questions

None.
