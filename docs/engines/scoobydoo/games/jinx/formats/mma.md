# Scooby-Doo! Jinx at the Sphinx: sounds (`.MMA`)

> **Status:** decoded · **Code:** `src/engines/scoobydoo/formats/sounds.cpp` · **Checked on:** every sound in `HD.MMA` and `Mummy.MMA` split into its parts and decoded, the table read to its end (December 2026) · **Confidence:** from the code unless marked

## Overview

The game's speech, music and effects are in two MMFW resource files
([mmfw.md](mmfw.md)): `HD.MMA`, 507 sounds on the hard disk, and
`Mummy.MMA`, 1,305 on the CD. Each has the files' header, offsets, and
names and times, then the sounds' table below, then the sounds.

Speech is EPAC with lips (flags 69), music EPAC with two channels
(flags 13); the SoundBytes sounds are the sign-in's prompts, effects
and a few lines. Of the 1,812 sounds in the two files, 1,676 are EPAC
([EPAC](epac.md)) and 136 SoundBytes.

1,614 have lips (bit 0x40 of the flags, set in speech's 69), and those are the
spoken lines a translation gives subtitles for
([translation.md](../systems/translation.md)).

## Layout

### The table

Read at `0x41df20`. Each field is held for all *n* sounds at once, one
field after the other, as in the pictures' table. The table ends with
the last field: the program checks that nothing is left (`0x41e6c1`),
and in both files it is 2 + 10 × *n* bytes *(confirmed)*.

| Size | Field |
|---|---|
| 2 | 8, or the program refuses the file |
| *n* | The sound's flags ([The flags](#the-flags)) |
| *n* | Its codec ([The codec](#the-codec)) |
| 4 × *n* | With lips, how many lip shapes; else 0. Kept only for sounds with lips |
| 4 × *n* | Its size once unpacked, 16-bit samples. Kept only for sounds with a codec |

### The flags

| Bits | What they mean |
|---|---|
| 0 and 1 | Its rate, by a code (`0x41dc80`): 0 is 11,025 a second, 1 is 22,050, else 44,100 (`0x41dd00`). 1 in every sound |
| 2 | 16-bit samples (`0x41dca0`): set in every sound |
| 3 | Two channels (`0x41dcc0`) |
| 4 and 5 | A number (`0x41dce0`) that moves the samples' start 4 bytes on, and divides a read's size by the codec's own number (`0x41bbb0`): 0 in every sound |
| 6 and 7 | Lips (`0x41dd90`): 1 in every sound with them, else 0 |

The flags are 69 in 1,612 sounds, 5 in 160, 13 in 38 and 77 in 2.

A sound's length in milliseconds (`0x41dd00`) is its size in bytes over
its rate, halved for 16-bit samples and halved again for two channels.
Its size is the unpacked size if it has a codec, else the entry's size
less its lips (`0x41de70`).

### The codec

| Bits | What they mean |
|---|---|
| 0 and 1 | The codec (`0x41de30`): 1 SoundBytes, 2 EPAC |
| 2 to 6 | A number (`0x41de50`): 2 in SoundBytes, 8 or 15 in EPAC. Only read where flags 4 and 5 aren't 0, so never in play |

### Lips and time

A lip shape is a 25th of a second: the game reads a line's lips at its
sound's position in milliseconds over 40 (`0x4116d0`). Every sound's
rate code gives 22,050 a second, and the game's sound buffers are set up
so (16-bit, one channel, by DirectSound in a run). A 25th of a second
is then 1,764 bytes, and every sound with lips longer than six seconds
has an unpacked size between 1,753 and 1,777 times its number of shapes
*(confirmed)*. `Note1.AIF`, a SoundBytes sound, decoded at that rate is
a note of 552 Hz, a C♯.

### The entries

An entry is, in turn:

- **Its lips**, if flag 64 is set: a byte for each 25th of a second,
  0 to 40, how open the mouth is: the game picks the speaker's mouth by
  it ([the scripts' lips](../systems/scripts.md#lips)).
- **For EPAC, its blocks' sizes:** a two-byte size for each block of
  1,024 samples a channel (2,048 unpacked bytes, 4,096 with two
  channels), then the blocks. For every EPAC sound in both files the
  lips, the sizes and the blocks come to the entry's size *(confirmed)*.
  The program passes each block to the decoder on its own (`0x428b60`,
  calling `0x45f470`), with the rate and channels from the flags.
- **For SoundBytes, a byte a sample**, interleaved by channel: half the
  unpacked size in every one *(confirmed)*. Read at `0x42c570`: a byte
  is looked up in a table of 256 16-bit values in `Scooby.exe` at
  `0x4a5eb8`. Codes 0 to 47 are levels, rising from 1 to 30,826, and
  128 to 175 the same below 0. The rest are steps added to the
  channel's last sample: 48 to 55 are 8 to 15 times 256, each 8 codes
  after a half of the last, down to 112 to 119 for 8 to 15, then 120 to
  127 for 0 to 7, and 176 on the same steps down. 248 is 0 itself, not
  a step.

EPAC is a transform coder built into the program, with a page of its
own: [EPAC](epac.md).

## In Reluva

- `src/engines/scoobydoo/formats/sounds.cpp` (`SoundFile`) reads the
  table and splits an entry into its lips, blocks and samples, and
  decodes the SoundBytes sounds with the table read from the player's
  own `Scooby.exe`, and the EPAC ones ([EPAC](epac.md#in-reluva)). It
  plays every sound at 22,050 a second, the rate every sound's flags
  give. `reluva-tool scoobydoo mma-sound <game folder> <file> <entry> <file.wav>`
  writes a sound out and lists its lips, and
  `reluva-tool scoobydoo mma-check <game folder> <file>...` reads every
  sound and decodes them all.

## Sources and checks

- **Where the facts come from:** `Scooby.exe`'s reader and accessors, at
  the addresses given, read with `reluva-tool pe-disasm`; the code that
  decodes SoundBytes read from its instructions and written out in our
  own words above; the game's sound buffers' format printed in a run of
  the interpreter.
- **How it was checked:** every entry's parts against its size, by
  `mma-check`; an EPAC block's input and output recorded from the
  decoder in a run, which found the blocks' sizes in the entry;
  `scoobydoo.unit.mmfw` on bytes built in the test.

## Open questions

None for the files the game has. What flags 4 and 5 were for no sound
uses.
