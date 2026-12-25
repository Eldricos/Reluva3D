# Test Drive: tunes (`TDSND.SND`)

> **Status:** decoded · **Code:** `src/engines/testdrive/formats/tunes.cpp` · **Checked on:** 1.1's EGA disk · **Confidence:** from the code unless marked

## Overview

Four tunes for the PC speaker, one note at a time.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | The size of what's used, 1,265: the last tune ends there. The other 1,414 bytes aren't part of any *(confirmed)* |
| 4 | 2 | How many tunes: 4 |
| 6 | 4 each | Their names: `sng1`, `sng2`, `sng4`, `sng3` |
| 22 | 4 each | Where each starts, from the end of this table |

A tune is a string of notes and commands, played by the timer's interrupt
(`0x6a1f`). A first byte of 0 or more is a note, then 16 bits for how long
it lasts, in ticks of 10 ms: one more than they say. 0 is silence; the rest
go up by semitones, by the table of the timer chip's divisors at `DS:0x6452`,
1 being 19.5 Hz.
Below 0 it's a command (the table at `0x6b42`):

| Byte | Then | What |
|---|---|---|
| -1 | | The end: on to the next tune if one waits, or silence |
| -2 | 1 byte | Notes stop short of their length by that divided by 2 to this power; 0, not at all. A tune without one has the last tune's, and the first 3 |
| -3, -4, -5 | 2 bytes | A repeat starts here, played this many times more: there can be three, each inside another |
| -6, -7, -8 | | That repeat's end: back to its start while there are times left |
| -9, -10, -11 | | If this is the repeat's last time, on to its end |

Each of the four is one repeat, played 400 times more: 36, 113, 147 and 87
notes, in the order they're in. Where each is played is on
[sound.md](../systems/sound.md#tunes).

## In Reluva

`readTunes` reads them all, and refuses a file with a tune that doesn't
come to its end or has a byte that isn't a step. The data viewer's page for
tunes draws them, `reluva-tool testdrive export` writes them as text, and
`TunePlayer` plays them ([sound.md](../systems/sound.md#in-reluva)).

## Sources and checks

- **Where the facts come from:** the program's interrupt routine, and the
  file.
- **How it was checked:** what each tune gives the speaker, at every tick,
  against what the original's own code does
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-sound-compared))
  *(confirmed)*. No tune uses the second and third repeats, nor -9 to -11.
