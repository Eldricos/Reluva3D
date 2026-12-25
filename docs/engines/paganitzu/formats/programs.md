# Paganitzu: texts in the programs (`.001`, `.002`)

> **Status:** partial · **Code:** `src/engines/paganitzu/formats/program.cpp` · **Checked on:** both releases of Part 1 · **Confidence:** confirmed unless marked

## Overview

A part's programs, `PAGA1.001` for Part 1's title and `PAGA1.002` for its game,
hold a few of the lines they show, rather than the
[file of messages](messages.md). Reluva has none of them, so it reads them from
the player's copy.

## Layout

Each program is packed by [LZEXE](../../../common/lzexe.md). Unpacked, its data
has each string of BASIC's as its length and its address, two bytes each, and
then its characters. `PAGA1.003` is among the first, and in both releases every
text is as far from it.

### The game's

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

### The title's

| From `PAGA1.003` | Characters | The text | Where it's written, x and y |
|---|---|---|---|
| `0x220` | 13 | Asks for Enter, under a page | 121, 199 |
| `0x6de` | 15 | Before the score, as a [name is typed](../systems/score-and-lives.md#the-high-scores) | 10, 118 |
| `0x696`, `0x6a8`, `0x6ba`, `0x6c8`, `0x6d4` | 13, 14, 10, 7, 5 | The names on the first table of high scores | [Its file](saves.md#high-scores) |

## In Reluva

`ProgramTexts` and `TitleTexts` unpack a program, find `PAGA1.003` in it and take
each text, if the length before it is the one it should be and it's all letters
and signs. A program with anything else there gives none of them: the game plays
without those words, and the log says so.

## Sources and checks

- **Where the facts come from:** `paga1.001` and `paga1.002`, where they write
  each text.
- **How it was checked:** the texts of 1.01 and 1.02 are the same. Each but the
  one on Al's hair and the last of the names was compared with the original's
  screen.

## Open questions

- Parts 2 and 3's texts, for phases 6 and 7 of
  [the plan](../PLAN.md#phases).
