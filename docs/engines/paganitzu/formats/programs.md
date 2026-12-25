# Paganitzu: texts in the programs (`.001`, `.002`)

> **Status:** partial · **Code:** `src/engines/paganitzu/formats/program.cpp` · **Checked on:** both releases of Part 1, and Part 2 · **Confidence:** confirmed unless marked

## Overview

A part's programs, such as `PAGA1.001` for Part 1's title and `PAGA1.002` for
its game, hold a few of the lines they show, rather than the [file of
messages](messages.md). Reluva has none of them, so it reads them from the
player's copy.

## Layout

Each program is packed by [LZEXE](../../../common/lzexe.md). Unpacked, its data
has each string of BASIC's as its length and its address, two bytes each, and
then its characters. `PAGA1.003`, or `PAGA2.003` in Part 2, is among the first.
In both releases of Part 1 every text is as far from it.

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

## In Reluva

`ProgramTexts` and `TitleTexts` unpack a program, find that file's name in it
and take each text, if the length before it is the one it should be and it's all
letters and signs. A program with anything else there gives none of them: the
game plays without those words, and the log says so.

## Sources and checks

- **Where the facts come from:** each part's programs, where they write each
  text.
- **How it was checked:** the texts of 1.01 and 1.02 are the same. Each but the
  one on Al's hair and the last of the names was compared with the original's
  screen. Of Part 2's, those on amulets, the dream and the shut way out were.

## Open questions

- Part 3's texts, for phase 7 of [the plan](../PLAN.md#phases).
