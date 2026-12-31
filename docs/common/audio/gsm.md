# GSM 06.10 speech

## What it is

The first digital mobile phones' speech codec, "full rate": 160 samples
in 260 bits, a fifth of 16-bit sound at the same rate. Reluva decodes it
in `src/audio/gsm.cpp` (`reluva::audio::GsmDecoder`).

## What Reluva supports

One channel, a frame at a time, given as its fields. How the fields are
packed into bits differs between files, so whoever reads a file unpacks
them. There's no reader for the standard's own 33-byte frames or for the
65-byte pairs in WAV files (format 0x31).

## The format

A frame's fields, in the standard's order:

| Bits | Field |
|---|---|
| 6, 6, 5, 5, 4, 4, 3, 3 | Eight log area ratios: the shape of the voice's filter |
| Four times: 7 | How far back the sound repeats, 40 to 120 samples |
| 2 | How strongly |
| 2 | Where the first pulse is |
| 6 | The pulses' size |
| 13 of 3 | The pulses, three samples apart |

Each quarter of 40 samples is the sound so far, repeated, with its pulses
added. All 160 go through a lattice filter whose coefficients slide from
the last frame's over the first 40, then through one that brings back the
low notes. The sums are the standard's, in 16 bits with saturation, so
every decoder gives the same samples.

## Sources and checks

- **Where the facts come from:** ETSI's published standard, GSM 06.10
  (also ETS 300 961); the sections are named in the code.
- **How it was checked:** the 15,989,280 samples of Rogue Squadron 3D's
  speech are the same as libsndfile's decoder gives, every one
  *(confirmed)*; `common.unit.audio` has a sum of its samples for made-up
  frames.
- **Confidence:** published.

## Used by

- **`factor5`**: Rogue Squadron 3D's speech
  ([its README](../../engines/factor5/games/rogue/README.md#its-files)).
