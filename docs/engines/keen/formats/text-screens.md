# Commander Keen: text screens

> **Status:** decoded · **Code:** `src/engines/keen/dos_screen.cpp` · **Checked on:** the nine screens of the five games · **Confidence:** confirmed unless marked

## Overview

Full screens of coloured text for DOS, as BASIC's `BSAVE` wrote them:

| Screen | Episodes 1 to 3 | 4 and 5 |
|---|---|---|
| shown as the game starts, with what it found of the machine | none | in the program |
| left behind as it ends | in the program | in [`EGAGRAPH`](galaxy-graphics.md) |
| for a machine with too little memory *(inferred)* | none | in `EGAGRAPH` |

## Layout

| Offset | Type | What |
|---|---|---|
| 0 | u8 | FDh |
| 1 | u16, u16 | where it goes in memory: segment B800h, offset 0 |
| 5 | u16 | its length, 4,000 |
| 7 | 4,000 bytes | 25 rows of 80: a letter (code page 437), then its colours |
| 4007 | u8 | 1Ah |

A letter's colours are the letter's in the bottom four bits and what's
behind it in the next three; the top bit makes it blink.

## In Reluva

`readDosScreen` gives the 4,000 bytes. The data viewer and `reluva-tool keen export` draw it in Reluva's
own font, with blinking letters still.

## Sources and checks

- **Published:** the format is Microsoft's, in its BASIC manuals; the text
  mode's letters and colours are IBM's.
- **Checked:** the starting and leaving screens of all five games, by eye,
  against the originals' in DOSBox. On the starting one the game writes what it
  found over the picture. `keen.unit.vorticons` and `keen.unit.galaxy` read
  made-up ones.
