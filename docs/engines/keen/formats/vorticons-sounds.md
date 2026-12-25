# Commander Keen: episodes 1 to 3's sounds (`SOUNDS`)

> **Status:** decoded · **Code:** `src/engines/keen/vorticons/sounds.cpp` · **Checked on:** the three games' sounds, release 1.31 · **Confidence:** confirmed unless marked

## Overview

The sounds for the [PC speaker](../../../common/audio/pc-speaker.md), all in
one file: `SOUNDS.CK1` in episode 1, and the same thing inside the program in
[2 and 3](vorticons-program.md). There are 41, 42 and 45. There's no music.

## Layout

| Offset | Type | What |
|---|---|---|
| 0 | 4 characters | `SND` and a 0 |
| 4 | u16 | the size of it all, in bytes |
| 6 | u16 | 63, the entries there's room for |
| 8 | | not used; 60 is the first word |
| 16 | 16 bytes each | an entry for each sound, from 1 on |

An entry:

| Offset | Type | What |
|---|---|---|
| 0 | u16 | where its notes are |
| 2 | u8 | its priority |
| 3 | u8 | 8 in every one: read by nothing in the program *(from the code)* |
| 4 | 12 characters | its name; `__UnNamed__` where there's no sound |

The notes are words, up to FFFFh: what the PC's timer divides its clock by,
or 0 for silence.

## Behaviour

- **Playing** (0xbef3 in episode 1): a sound starts if its priority is at
  least that of the one being played, which it replaces.
- **Steps** (0xbf97): the game has the timer interrupt it every 8,192
  clocks, 145.65 times a second, and each time plays the next note. The
  published rate is 140.
- **Notes:** each is sent to the timer again at each step, with its mode, so
  that the wave starts over.
- **The end** is a step of its own, so the last note is heard whole.

## In Reluva

`readSounds` gives the named sounds with their priorities and notes, and
`toSound` one of them as a sound to play. The data viewer plays them, and
`reluva-tool keen export` writes them as WAV files.

## Sources and checks

- **Published:** ModdingWiki's page on
  [these sounds](https://moddingwiki.shikadi.net/wiki/Inverse_Frequency_Sound_format).
- **From the code:** episode 1's program, for playing.
- **Checked** against DOSBox 0.74, whose sound was recorded as the games ran
  and compared half wave by half wave: in episode 2, `WLDENTERSND` and
  `KEENJUMPSND` (97% within 5% of the pitch) and `keensleft` (99%); in
  episode 3, `WLDENTERSND` (95%), `KEENDIESND` (97%) and `keensleft` (99%).
  They agree at 145.65 steps a second and not at 140. The rest are where
  notes change. In episode 1 only the steps of Keen's walk were recorded,
  too short to tell the rate by.
- `keen.unit.vorticons` covers the layout, and the game-files tests keep a
  digest of the notes.

## Open questions

- DOSBox doesn't start the wave over as the program asks. A recording of a
  real machine would show how much that changes low notes.
