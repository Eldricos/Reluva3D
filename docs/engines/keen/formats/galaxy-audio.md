# Commander Keen: episodes 4 and 5's sounds and music (`AUDIO`)

> **Status:** decoded · **Code:** `src/engines/keen/galaxy/audio.cpp` · **Checked on:** the two games' files, release 1.4 · **Confidence:** confirmed unless marked

## Overview

Each sound twice, for the [PC speaker](../../../common/audio/pc-speaker.md)
and for [AdLib](../../../common/audio/adlib.md), and the music, for AdLib
alone. Where each part is, and how it's packed, is in the
[program](galaxy-program.md).

## Layout

| What | Episode 4 | 5 |
|---|---|---|
| Sounds for the speaker | 0 to 51 | 0 to 63 |
| The same for AdLib | 52 to 103 | 64 to 127 |
| Recorded sounds: all empty | 104 to 155 | 128 to 191 |
| Songs | 156 to 161 | 192 to 205 |

A part starts with its size unpacked (u32), then is packed with the program's
dictionary. After the last sound of each kind come the letters `!ID!`. The
offsets of the empty parts are further on than where the songs start, so they
aren't in order there.

**A sound for the speaker:** its length (u32), its priority (u16), then a byte
for each step: what the timer divides its clock by, over 60, or 0 for
silence.

**A sound for AdLib:**

| Offset | Type | What |
|---|---|---|
| 0 | u32 | its length, in steps |
| 4 | u16 | its priority |
| 6 | 16 bytes | the voice: registers 20h, 23h, 40h, 43h, 60h, 63h, 80h, 83h, E0h, E3h, then six not used |
| 22 | u8 | the octave |
| 23 | a byte each | the notes: register A0h's value, or 0 to let the key go |

**A song:** how many bytes follow (u16), then for each write a register, its
value (u8 each), and how many ticks to wait after it (u16).

## Behaviour

Places are episode 4's.

- **The clock:** with music on, the timer interrupts the game every 2,128
  clocks, 560.7 times a second. A song goes on by a tick each time, and a
  sound by a step every fourth, 140.2 a second. Without music there are 140.1
  interrupts a second, a step each.
- **A sound's end:** it's silenced as its last note is written, in the same
  step, so that note isn't heard (0x1885f for the speaker, 0x18ae4 for
  AdLib).
- **The speaker** (0x18820) is told a note only when it changes.
- **AdLib** (0x18901, 0x18aa5): a sound takes the first voice. Register C0h
  isn't written, though the sound has bytes to spare.
- **Songs** (0x18b1e): every write that's due is made, then the clock goes on.
  At the end it goes back to the start and starts over a tick later, whatever
  the last write says to wait.
- **A quieter setting** lowers a sound to three quarters of its level on AdLib.
- **A sound** of lower priority than the one that's heard isn't started.

## In Reluva

- `toSound` makes either kind of a sound into one to play; `SongStream` plays
  a song as it goes, over and over or a number of times. Neither has the
  other's voice taken from it: a song and a sound are two chips, until the
  game has them share one.
- `reluva-tool keen registers` lists a song's writes with their ticks, to
  compare with a recording of the original's.
- The data viewer plays them, and `reluva-tool keen export` writes them as WAV
  files.

## Sources and checks

- **Published:** ModdingWiki's pages on
  [these files](https://moddingwiki.shikadi.net/wiki/AudioT_Format) and
  [songs](https://moddingwiki.shikadi.net/wiki/IMF_Format), for the layouts.
- **From the code:** both programs, for the clock, the ends and the order of
  writes.
- **Checked** against DOSBox 0.74's recording of what each game wrote to the
  chip:
  - Episode 4's first song: all 1,280 changes match, in order and to the
    tick, past where it starts over. Episode 5's song 11: all 1,119. Their
    times agree with 560.7 ticks a second to a millisecond, then two after
    the song starts over.
  - Episode 4's sound 34: all 54 notes, at 140.2 steps a second.
  - For the speaker, without an AdLib: episode 4's sounds 34 and 35 (96% of
    half waves within 5% of the pitch) and episode 5's 35 (97%), at 140.1
    steps a second.
- `keen.unit.galaxy` covers a made-up song's length and going round, and both
  kinds of sound; the game-files tests keep a digest of each.
