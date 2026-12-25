# WAV sound data

## What it is

The sound formats of Windows' `.wav` files, which AVI movies' sound tracks
use too. Decoded by `src/audio/wav.cpp`: `decodeWav` for a file,
`readWavFormat` and `decodeWavData` for data with its format apart,
`wavFormatTag` for a file's format tag alone.

## What Reluva supports

Mono and stereo, at any rate:

| Tag | Format | Bits |
|---|---|---|
| 1 | PCM | 8, 16 |
| 2 | Microsoft ADPCM | 4 |
| 6 | A-law | 8 |
| 7 | mu-law | 8 |
| 0x11 | IMA ADPCM | 4 |
| 0x55 | [MP3](mp3.md) | any |

A `smpl` chunk's first loop is kept; a `fact` chunk's length cuts the
padding off ADPCM's last block, and MP3's last frame. MP3 whose frames are
of another rate or number of channels than the format says is refused.

## The format

**MP3** (`MPEGLAYER3WAVEFORMAT`) adds, after the usual fields and their
size (12), an ID, padding flags, a block's size, frames a block and the
encoder's delay; the data is frames as an MP3 file has them, and is decoded
whole, so those are passed over.

**A-law and mu-law** are ITU-T G.711's: a byte is a sign, a power of 2 and 4
bits after it.

**Microsoft ADPCM** comes in blocks of the format's block size. After the
format come, at 18 and 20, the frames to a block and a count of pairs of
coefficients, then the pairs; without them, the seven standard ones are
used. A block starts, each field for the left channel and then the right,
with the number of a pair (a byte), the step, the second sample and the
first (words). Then each half byte, the high one first and the channels in
turn, is a signed code:

- predicted = (last x first coefficient + the one before x second) / 256
- sample = predicted + code x step, kept within 16 bits
- step = step x adaptation[code] / 256, at least 16

## Sources and checks

- **Confidence:** published: Microsoft's *New Multimedia Data Types and Data
  Techniques* (1994) for the ADPCM formats, Microsoft's documentation of
  `MPEGLAYER3WAVEFORMAT` for MP3's, ITU-T G.711 for the others.
- **Checked** by `common.unit.midi`, `common.unit.audio`'s "mp3 stream"
  (a WAVE file of MP3), and by hand against FFmpeg 6 on 1.3
  seconds of tones and noise it had encoded, mono and stereo: Microsoft
  ADPCM, A-law and mu-law came out the same in every sample.

## Used by

- Every engine with `.wav` files, through `audio::decodeSound`.
