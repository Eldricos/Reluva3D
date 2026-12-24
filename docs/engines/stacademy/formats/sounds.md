# Star Trek: Starfleet Academy: sounds and music (`.ACM`, `.SCM`)

> **Status:** decoded · **Code:** `src/engines/stacademy/formats/sounds.h` · **Checked on:** English 1.00, 2,364 files · **Confidence:** confirmed

## Overview

Effects, the computer's and crew's voices, and the music: in the archives
(`SOUNDS`, `MUSIC`), and the missions' voices on the CDs. All are at 22,050
a second; the music is stereo.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `SFAD` |
| 4 | 4 | `n`, big-endian: 1,024 in every file |
| 8 | n | The sound's first `n` bytes as plain 16-bit samples, little-endian |
| 8 + n | | The whole sound, as [Interplay's ACM](../../../common/audio/interplay-acm.md) |

A few files are ACM alone.

## Behaviour

The program decodes the ACM part and plays the plain samples in place of its
first ones (0x401320).

## In Reluva

`decodeGameSound`. The viewer's Sounds page draws and plays them;
`reluva-tool stacademy sound` writes one as a WAVE file.

## Sources and checks

- **Where the facts come from:** the program opens them at 0x401190 and
  decodes them at 0x401320.
- **How it was checked:** every file decodes to its length; 265 of them
  the same as by the program's own decoder, sample by sample.
