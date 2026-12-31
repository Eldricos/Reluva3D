# Rogue Squadron 3D: songs (`_SNG`)

> **Status:** decoded · **Code:** `src/engines/factor5/formats/song.cpp` · **Checked on:** English 1.3, all 97 files · **Confidence:** inferred unless marked

## Overview

The music, in `data/sound/`: notes for instruments of the
[sound library](snd.md), as MIDI has them. Up to 64 tracks play patterns
of notes, several tracks often sharing one.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Where the table of tracks is: 64 places, 0 for a track not used |
| 4 | 4 | Where the table of patterns is; it ends where the tempos start |
| 8 | 4 | Where the tracks' channels are: 64 bytes |
| 12 | 4 | Where the tempos are: pairs of a tick and beats a minute, ended by `0xFFFFFFFF` |
| 16 | 4 | Beats a minute at the start |
| 20 | 4 | Unknown |

### A track

Steps of 12 bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | The tick it starts at |
| 4 | 1 | The instrument, or `0xFF` for the one it has |
| 5 | 1 | The volume, or `0xFF` |
| 8 | 2 | The pattern; -1 ends the track, -2 sends it back to loop |

### A pattern

12 bytes, then events of 8:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | The tick, from the pattern's start |
| 4 | 2 | A note's length |
| 6 | 1 | A note's key |
| 7 | 1 | How hard it's struck |

With both of the last two bytes at `0x80` or more it's a MIDI controller:
its number in the last byte's lower 7 bits, its value in the other's. Both
`0xFF` ends the pattern. With one of the two above, its meaning is
unknown.

## In Reluva

`factor5::parseSong`. The data viewer's *Songs* page draws the notes.
Reluva doesn't play them: the hosted game does.

## Sources and checks

- **Where the facts come from:** the files' bytes.
- **How it was checked:** every track, pattern and tempo of every file is
  read to its end, and drawn, the notes make chords and lines.
  `factor5.unit.formats` reads a song built in the test.

## Open questions

- The third kind of event, and where a loop goes back to.
- How many ticks are in a beat.
