# Rogue Squadron 3D: the sound library (`_SND`) and `.SAD` sounds

> **Status:** partial · **Code:** `src/engines/factor5/formats/sound.cpp` · **Checked on:** English 1.3, 179 samples and 21 `.SAD` files · **Confidence:** confirmed unless marked

## Overview

The samples and the `.SAD` sounds are read; two of the library's files aren't.

In `data/sound/`, four files for Factor 5's own sound library, which plays
the effects and the [songs](sng.md):

| File | What it holds |
|---|---|
| `samp_SND` | The samples, one after another: 16-bit, little-endian, one channel |
| `sdir_SND` | The list of them, below |
| `pool_SND` | How sounds are made from samples *(guessed)*. Not read |
| `proj_SND` | Which sounds, instruments and songs belong together *(guessed)*. Not read |

The front end has 21 sounds of its own in [`BUNDLE.000`](bundle.md), in
`.SAD` files.

## Layout

### `sdir_SND`

24 bytes for each sample, ended by `0xFFFFFFFF`:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Its number |
| 4 | 4 | Where it is in `samp_SND` |
| 8 | 2 | Samples a second |
| 11 | 1 | The MIDI key it sounds at that rate |
| 12 | 4 | How many samples long |
| 16 | 4 | Where its loop starts, in samples |
| 20 | 4 | How long its loop is; 0 for none |

### `.SAD`

One `SAUD` chunk of others: a 4-letter name and a **big-endian** size that
leaves out those 8 bytes.

| Chunk | What it holds |
|---|---|
| `STRK`, `FLAG` | Not used by Reluva |
| `SD6M` | The sound: 16-bit little-endian, unsigned, so `0x8000` is silence |
| `SHDR` | Samples a second, in its first 2 bytes: 22050 in all |

## In Reluva

`factor5::parseSampleList`, `readSample` and `parseFrontEndSound`. The
data viewer's *Samples* and *Front End Sounds* pages draw and play them.

**Not read:** `pool_SND` and `proj_SND`. The hosted game plays its sounds
by its own code, so nothing needs them, and readable accounts of the
library are decompilations, which aren't read for this
([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#sources)).

## Sources and checks

- **Where the facts come from:** the files' bytes.
- **How it was checked:** the samples follow one another through
  `samp_SND` and every loop is inside its sample; their waveforms were
  looked at, and nobody has listened to them. `factor5.unit.formats` reads
  files built in the test.

## Open questions

- `pool_SND` and `proj_SND`.
