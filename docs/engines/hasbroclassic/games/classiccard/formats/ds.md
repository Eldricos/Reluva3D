# Parker Brothers Classic Card Games: the sound effects (`classic.ds`)

> **Status:** partial · **Code:** `src/engines/hasbroclassic/formats/sounds.cpp` · **Checked on:** the English CD's one file, `Sounds/classic.ds`, every entry (December 2026) · **Confidence:** confirmed unless marked

## Overview

One file of 161 named sounds. It holds the data of 84 of them, the
effects of both the card and the board games: `cardflip.wav`,
`button.wav`, `Castling.wav`. The other 77 are names only, of files kept
apart: 71 of the characters' voices, in the install's `Wav/`, and the six
tracks of music, in the CD's. The other ten files in the install's `Wav/`
(`G1.wav`, `VG6.wav`) are voices whose sound is held here too.

Beside it, `classic.dwd` has the same names, with no sizes and no data.
The program never opened it in the [trial](../research/trial.md), and
doesn't name it.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0x00000 | 2,048 × 204 | The entries, 161 in use, from the first |
| 0x66000 | 4 | How many are in use: 161 |
| 0x66004 | 4 | 153,600; its meaning isn't known |
| 0x66008 | | The sounds, one after another in the entries' order |

### An entry

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | The sound's size; 0xffffffff for one that's a file of its own |
| 0x04 | 4 | Where it starts in this file; for a file of its own, nothing of use |
| 0x08 | 128 | Its name, ended by a 0; what follows the 0 can be anything |
| 0x88 | 4 | 0 for 84 entries and 1 for 77: whether it's a file of its own *(inferred)* |
| 0x8c | 4 | 66, or 73 for the six tracks of music |
| 0x90 | 4 | An address left from the tool that wrote the file *(inferred)* |
| 0x94 | 4 | 0 |
| 0x98 | 50 | The sound's format, a `WAVEFORMATEX` with what follows it |
| 0xca | 2 | Padding |

The formats are two: Microsoft ADPCM, one channel, 22,050 a second, in
blocks of 512 bytes (1,012 samples), with its seven standard pairs of
coefficients; and, for the music, 16-bit PCM in stereo at 22,050. Every
sound held here is ADPCM, and a whole number of blocks.

## Behaviour

Sounds go by their entry's number, counted from 1: `charsound.dat` gives
[each character's voices](eng.md#charsounddat) so.

The program opens it as `Classic.ds` once, and keeps it open. It unpacks
each sound to PCM with Windows' ACM as it's needed, from one memory file
to another (`0x578d53`, `0x5791a8`), and plays it with DirectSound
*(from the code)*.

## In Reluva

`SoundBank` reads the entries, and unpacks a sound with the shared
[ADPCM decoder](../../../../../common/audio/adpcm.md).

- The data viewer's Sounds page lists and plays them, with the voices and
  the music from the two `Wav` folders.
- `reluva-tool hasbroclassic sounds` unpacks every one, or saves one.

## Sources and checks

- **Where the facts come from:** the file, its fields compared over every
  entry, and the addresses given.
- **How it was checked:** the 84 sounds' offsets follow on from one
  another, from the entries' end to the file's last byte. In the trial
  the program unpacked and played them. The game-files test's `data` step
  unpacks each, and the voices apart
  ([TESTING.md](../TESTING.md#the-game-files-test));
  `hasbroclassic.unit.sounds` reads a made-up file.

## Open questions

- The value at `0x66004`, and the 66 and 73 at an entry's 0x8c.
