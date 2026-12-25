# Test Drive: tunes (`TDSND.SND`)

> **Status:** partial · **Code:** `src/engines/testdrive/game_files.cpp` (its names only) · **Checked on:** 1.1's EGA disk · **Confidence:** from the code unless marked

## Overview

Four tunes for the PC speaker, one note at a time.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | 1,265: not worked out; the file is 2,679 bytes |
| 4 | 2 | How many tunes: 4 |
| 6 | 4 each | Their names: `sng1`, `sng2`, `sng4`, `sng3` |
| 22 | 4 each | Where each starts, from the end of this table |

A tune is a string of notes and commands, played by the timer's interrupt
(`0x6a1f`). A first byte of 0 or more is a note, then 16 bits for how long
it lasts, in ticks of 10 ms. 0 is silence; the rest go up by semitones, by
the table of the timer chip's divisors at `DS:0x6452`, 1 being 19.5 Hz.
Below 0 it's a command (the table at `0x6b42`):

| Byte | Then | What |
|---|---|---|
| -1 | | The end: on to the next tune if one waits, or silence |
| -2 | 1 byte | Notes stop short of their length by that divided by 2 to this power; 0, not at all |
| -3, -4, -5 | 2 bytes | A repeat starts here, played this many times more: there can be three, each inside another |
| -6, -7, -8 | | That repeat's end: back to its start while there are times left |
| -9, -10, -11 | | If this is the repeat's last time, on to its end |

## In Reluva

Verify Game Files checks that the names are there. Nothing plays them yet.

## Sources and checks

- **Where the facts come from:** the program's interrupt routine, and the
  file.
- **How it was checked:** not yet against the original's sound.

## Open questions

- The number at 0.
- Which tune is played where.
