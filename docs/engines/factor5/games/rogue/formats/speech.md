# Rogue Squadron 3D: the speech (`speech`)

> **Status:** decoded · **Code:** `src/engines/factor5/formats/sound.cpp`, `src/audio/gsm.cpp` · **Checked on:** English 1.3, all 546 clips · **Confidence:** from the code unless marked

## Overview

What the pilots and the missions' voices say, 30 minutes of it in one
file, packed with [GSM 06.10](../../../../../common/audio/gsm.md), the
first digital mobile phones' codec.

## Layout

All numbers are **big-endian**.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | How many clips: 546 |
| 4 | 4 each | Where each clip is, from the file's start, in the lowest 24 bits. Bit 24 is set for the clips at 16000 samples a second |

### A clip

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `MORT` |
| 4 | 2 | How many frames of 160 samples |
| 6 | 2 | Samples a second: 8000 in 440 clips, 16000 in 106 |
| 8 | 4 | The clip's size in 4-byte words, this header included |
| 12 | | The frames |

The frames are a stream of bits, read from each word's **lowest** bit up
(`0x5bd7d3`). They come in runs:

| Bits | Field |
|---|---|
| 1 | 1 for a silent run, 0 for one with sound |
| 4 or 7 | The run's frames less one: 4 bits when silent, 7 with sound |

A silent run has nothing more: each of its frames is 160 zeros, and the
decoder's state waits. A run with sound has each frame's fields, 260 bits,
in the standard's order.

## In Reluva

`factor5::parseSpeech` and `readSpeech`. The data viewer's *Speech* page
draws and plays the clips.

## Sources and checks

- **Where the facts come from:** the program's own decoder
  (`0x5bc5c7`), which has the standard's constants and steps.
- **How it was checked:** in every clip the frames end within the last
  word. The 15,989,280 samples of the runs with sound, their fields packed
  as the standard's 33-byte frames, are the same from libsndfile's
  decoder, every one *(confirmed)*. Nobody has listened to them.
  `factor5.unit.formats` reads clips built in the test.

## Open questions

- Which string of `voice_TXT` goes with which clip.
