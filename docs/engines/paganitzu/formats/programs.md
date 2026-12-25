# Paganitzu: texts in the programs (`.002`)

> **Status:** partial · **Code:** `src/engines/paganitzu/formats/program.cpp` · **Checked on:** both releases of Part 1 · **Confidence:** confirmed unless marked

## Overview

A part's game program, `PAGA1.002` for Part 1, holds a few of the lines the
game shows, rather than the [file of messages](messages.md). Reluva has none of
them, so it reads them from the player's copy.

## Layout

The program is packed by [LZEXE](../../../common/lzexe.md). Unpacked, its data
has each string of BASIC's as its length and its address, two bytes each, and
then its characters. The file names come first, `PAGA1.003` the first of them,
and in both releases every text is as far from it:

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

## In Reluva

`ProgramTexts` unpacks the program, finds `PAGA1.003` in it and takes each
text, if the length before it is the one it should be and it's all letters and
signs. A program with anything else there gives none of them: the game plays
with those boxes empty, and the log says so.

## Sources and checks

- **Where the facts come from:** `paga1.002`, where it writes each text.
- **How it was checked:** the texts of 1.01 and 1.02 are the same, and each but
  the one on Al's hair was compared with the original's screen.

## Open questions

- Parts 2 and 3's texts, for phases 6 and 7 of
  [the plan](../PLAN.md#phases).
