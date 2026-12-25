# Carmen Sandiego: sounds and tunes

> **Status:** partial · **Code:** none yet · **Checked on:** version 1.1, all 100 sounds · **Confidence:** confirmed unless marked

## Overview

Four of the [resource files](dat.md) are sounds. A sound has the same id
in each file that has it, and the program plays the one that suits the
computer's sound *(from the code)*.

| File | Sounds | For |
|---|---|---|
| `IBM_SND.DAT` | 62 | the PC speaker: effects (10005 to 10950) and every tune (11000 to 13000) |
| `DIGISND1.DAT` | 3 | digitised effects |
| `DIGISND2.DAT` | 22 | digitised effects |
| `MIDISND.DAT` | 13 | sound cards: the tunes, 11000 to 13000 |

## Layout

All numbers are little-endian but a MIDI file's.

### For the PC speaker

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | 0 or 0x80: not known |
| 1 | 2 | ticks a second: 72, 144, 288 or 576 |
| 3 | 3 each | the notes: `u16` frequency in Hz (0 a rest, else 19 to 15,000), `u8` length in ticks |
| end | 2 | 0x0012, in place of a frequency |

### Digitised

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | 1 or 0x81: not known |
| 1 | 2 | samples a second: 5,500, 7,000, 8,000, 11,000 or 22,000, and 0 in one sound |
| 3 | 4 | how many samples |
| 7 | 1 | bits a sample: 8 |
| 8 | | the samples, unsigned |

### Tunes for sound cards

A byte, 2, then a standard MIDI file: format 1, 480 ticks to a quarter
note, a track for the tempo and six to nine for the parts, each on a
channel of its own.

**The parts' programs aren't General MIDI's.** They are 0 to 11, numbers
in the game's own table of instruments, so on a General MIDI device the
tunes would play with the wrong ones.

### The instruments

Resources 1, 2 and 3 of `CAR4.DAT`: a byte, 12, then 12 instruments.

| Id | Bytes each | For |
|---|---|---|
| 1 | 16 | AdLib, Game Blaster and Sound Blaster *(from the code)* |
| 2 | 6 | Covox *(from the code)* |
| 3 | 5 | Tandy *(from the code)* |

## Behaviour

The program chooses the device at 0000:13a6 *(from the code)*. A word on
its command line names one: `adlib` (1), `gblast` (2), `sblast` (3),
`covox` (4) or `tandysnd` (6), by the numbers it uses inside. `gblast` and
`sblast` can end in the card's port, 21 to 26 for 0x210 to 0x260. With
none, or if the card isn't there, it looks for one itself. It then loads
the instruments for that device, by the table above.

`stdsnd` clears a byte that says something else about the sound (DS:4eab),
not traced yet.

## In Reluva

Not read yet: phases 3 and 5 of the [plan](../PLAN.md). The shared FM synth
([fm.md](../../../common/audio/fm.md)) has General MIDI's instruments, and
will have to take the game's.

## Sources and checks

- **Where the facts come from:** the files, and `CARMEN.EXE` at the
  address above.
- **How it was checked:** a prototype read all 100 to their exact ends,
  and each MIDI file's every event.

## Open questions

- The first byte of a speaker or digitised sound: its high bit may ask
  for it to be repeated *(guessed)*.
- The sound with no sample rate.
- The fields of an instrument, and which of them each of table 1's three
  cards uses.
- Which effects are played from which of the two digitised files, and
  when.
