# Carmen Sandiego: sounds and tunes

> **Status:** partial · **Code:** `src/engines/carmen/formats/sound.cpp` · **Checked on:** version 1.1, all 100 sounds · **Confidence:** confirmed unless marked

## Overview

Four of the [resource files](dat.md) are sounds. A sound has the same id
in each file that has it, and the program plays the one that suits the
[computer's sound](../systems/sound.md).

| File | Sounds | For |
|---|---|---|
| `IBM_SND.DAT` | 62 | the PC speaker: effects (10005 to 10950) and every tune (11000 to 13000) |
| `DIGISND1.DAT` | 3 | digitised effects |
| `DIGISND2.DAT` | 22 | digitised effects |
| `MIDISND.DAT` | 13 | sound cards: the tunes, 11000 to 13000 |

## Layout

All numbers are little-endian but a MIDI file's.

Every sound's first byte says what it is *(from the code)*:

| Bits | What |
|---|---|
| 0, 1 | 0: for the PC speaker; 1: digitised; 2: MIDI (0857:8912) |
| 7 | set: it's played over and over until it's stopped (0857:8e34, 0857:8a71) |

### For the PC speaker

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | 0, or 0x80 in eight that repeat |
| 1 | 2 | ticks a second: 72, 144, 288 or 576 |
| 3 | 3 each | the notes: `u16` frequency in Hz (0 a rest, else 19 to 15,000), `u8` length in ticks, 0 for 256 |
| end | 2 | 0x0012, in place of a frequency |

Three have no notes: 10024, 10225 and 10256. A frequency from 1 to 18 is a
command *(from the code)*: 1 asks for a vibrato, which no sound does, and
any other ends the sound (0857:8e49).

### Digitised

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | 1, or 0x81 in three that repeat |
| 1 | 2 | samples a second: 5,500, 7,000, 8,000, 11,000 or 22,000, and 0 in one sound, 10260, which the program gives a rate *(from the code)* |
| 3 | 4 | how many samples |
| 7 | 1 | bits a sample: 8 |
| 8 | | the samples, unsigned |

### Tunes for sound cards

A byte, 2, then a standard MIDI file: format 1, 480 ticks to a quarter
note, a track for the tempo and six to nine for the parts, each on a
channel of its own. No tune has the bit to be repeated.

**The parts' programs aren't General MIDI's.** They are 0 to 11, numbers
in the game's own table of instruments, so on a General MIDI device the
tunes would play with the wrong ones. A part that names none has the one of
its channel's number (0857:813e).

**Exclusive messages** at a tune's start are for the game's own drivers:
`f0 00 00 34`, then 1 for AdLib's, a command and its value, `f7`
(0857:80f4). Another first number is for another card's.

| Command | What |
|---|---|
| 0 | every key is that many half tones higher |
| 1 | a channel is turned off |
| 2 | and on again |

Tunes 12040 and 13000 are an octave higher by one. Five have others for a
number 2, which AdLib's driver passes over.

### The instruments

Resources 1, 2 and 3 of `CAR4.DAT`: a byte, 12, then 12 instruments.

| Id | Bytes each | For |
|---|---|---|
| 1 | 16 | AdLib, Sound Blaster, and Game Blaster *(from the code)* |
| 2 | 6 | Covox *(from the code)* |
| 3 | 5 | Tandy *(from the code)* |

One of AdLib's is registers of its OPL2 chip (0857:8332):

| Offset | Size | Register |
|---|---|---|
| 0 | 2 | none: 0x26 and 0x0a in all, not read there |
| 2 | 1 | 0xc0: feedback, and how the two operators are joined |
| 3 | 5 | the modulator's 0x20, 0x40, 0x60, 0x80 and 0xe0 |
| 8 | 5 | the carrier's, the same |
| 13 | 1 | which drum it is (0857:830e): 0, none, in all |
| 14 | 2 | none: 0 in all |

## Behaviour

Which device there is, which version of a sound it plays, and how each kind
is played are in [systems/sound.md](../systems/sound.md).

## In Reluva

Reluva reads the speaker's sounds, the digitised ones, the tunes and
AdLib's instruments; of the other two tables it only checks the size. The
data viewer's *Sounds* page plays them, a speaker's sound as a square wave
and a tune as AdLib does.

The vibrato isn't there, as no sound uses it: a sound that asked for it
would be refused. So would a tune timed in a film's frames, which the
program doesn't take, or one over ten minutes.

## Sources and checks

- **Where the facts come from:** the files, and `CARMEN.EXE` at the
  addresses above.
- **How it was checked:** `reluva-tool carmen check` reads all 100 to their
  exact ends, and each MIDI file's every event. The digitised sounds and
  the tunes it writes out are the same as those of a prototype in Python
  written apart from it. How they sound was compared with recordings of the
  original: [systems/sound.md](../systems/sound.md#sources-and-checks).

## Open questions

- The fields of a Covox and a Tandy instrument, and what Game Blaster takes
  from table 1, whose chip isn't an OPL2.
