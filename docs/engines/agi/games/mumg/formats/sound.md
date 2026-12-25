# Mixed-Up Mother Goose: sounds

> **Status:** decoded · **Code:** `src/engines/agi/formats/sound.cpp` · **Checked on:** the English DOS release, all 53 sounds · **Confidence:** confirmed unless marked

## Overview

A sound is a piece of music or an effect, written for the sound chip of the
IBM PCjr and the Tandy 1000: three parts that play tones, and one of noise.
They are resources of the volumes ([resources.md](resources.md)), listed in
`snddir`. How they're played is in [systems/sound.md](../systems/sound.md). Of the 53, 38 use the three tones, 12 use the noise too, and 3
have only the first part.

## Layout

All numbers are little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Where the first part is, from the sound's start |
| 2 | 2 | Where the second is |
| 4 | 2 | Where the third is |
| 6 | 2 | Where the noise is |

A part is notes, one after another, until a duration of `FFFF` (`0x7f41`).

### A note

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | How long it lasts, in 60ths of a second |
| 2 | bits 0-5 | The upper 6 bits of what the chip's clock is divided by |
| 3 | bits 0-3 | Its lower 4 bits; for noise, the kind of noise |
| 3 | bits 4-7 | The part: 8, 10, 12, or 14 for noise |
| 4 | bits 0-3 | How much softer than the loudest; 15 is silent |
| 4 | bits 4-7 | The part again: 9, 11, 13, or 15 for noise |

Bytes 2 to 4 are what the chip is sent: byte 3 first, then byte 2 for a tone
(`0x8030`), then byte 4. The upper halves of bytes 3 and 4 tell the chip
which part they are for.

The higher the divisor, the lower the tone: 111,861 Hz divided by it. That
is a 32nd of [the chip](../../../../../common/audio/sn76496.md)'s clock,
3.579545 MHz *(published)*. Sounds 12, 17, 22 and 32 each have one note of
divisor 0, a sixtieth long, just before their end.

## Behaviour

- The interpreter sets the computer's timer to go off 60 times a second,
  19,886 of its counts apart (`0x836c`), and plays by it (`0x8446`).
- On a PC, whose speaker plays one tone at a time, only the first part is
  played. Its divisor times 12 is given to the timer that drives the
  speaker (`0x8101`). The timer's clock is 1.193182 MHz
  *(published)*, so the speaker plays everything a whole tone lower than the
  chip.

## In Reluva

`parseSound` reads a sound's parts and notes. `reluva-tool agi sound` lists
them, with each tone in hertz.

## Sources and checks

- **Where the facts come from:** `agi`, at the addresses given: loading a
  sound (`0x505c`), starting it (`0x7ebb`) and playing it (`0x7f41`); the
  files; published descriptions of the chip (Texas Instruments' SN76496).
- **How it was checked:** all 53 sounds were read to each part's end, and
  every note's bytes 3 and 4 name the part they are in. In 51 the last part
  ends where the sound does; sounds 9 and 16 have zeros after it, up to a
  multiple of 256 bytes. `agi.unit.sound`, on a made-up sound.
