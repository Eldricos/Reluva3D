# Windows' ADPCM

## What it is

`src/audio/adpcm.{h,cpp}`: the two ADPCM codecs Windows came with, Microsoft
(WAV format 2) and IMA (0x11, also called DVI), which keep a sample in 4
bits. Both decode and encode.

## What Reluva supports

- One channel or two, any rate and block size, and a last block cut short.
- Microsoft's with the seven usual predictors, or those a WAV file brings.
- **Not supported:** IMA's 3-bit kind.

## The format

A wave is a row of blocks of one size, each of which decodes by itself.

**IMA.** A block starts with 4 bytes a channel: its first sample (s16), a
step index (u8), and a 0. Groups of 4 bytes a channel follow in turn, each 8
codes, the low nibble first. A code moves the sample by an eighth of the
step, and by the whole, half and quarter that its bits 2, 1 and 0 ask for;
bit 3 makes it a move down. Then the code moves the index in a table of 89
steps.

**Microsoft.** A block starts with 7 bytes a channel, each field for both
channels before the next:

| Size | Field |
|---|---|
| u8 | The predictor's number |
| s16 | The step |
| s16 | The block's second sample |
| s16 | Its first |

Then the codes, the high nibble first, the channels in turn. The next sample
is foretold from the two before it, each multiplied by one of the
predictor's two numbers, in 256ths. The code (signed, -8 to 7) times the step
is added. The step is then multiplied by a number for the code, in 256ths,
and is never under 16.

A WAV file's format has the samples in a block (u16) after its usual fields,
and for Microsoft's the number of predictors (u16) and those, two s16 each.

**Encoding** is free to choose a block's predictor and first step. Reluva
encodes each block with all seven predictors, starting from a step that makes
its first codes about half as large as they can be, and keeps the one that
comes nearest. IMA's step carries on from the block before.

## Sources and checks

- **Where the facts come from:** Microsoft's "New Multimedia Data Types and
  Data Techniques" (April 1994), which describes both and how to encode
  them. It leaves out how a code changes Microsoft's step, and the least
  step: those are the description on
  [MultimediaWiki](https://wiki.multimedia.cx/index.php/Microsoft_ADPCM).
- Neither says how the foretold sample is rounded when negative. Reluva
  rounds towards zero *(inferred)*, which can be one off for a sample.
- `common.unit.acm` decodes a block worked by hand and a WAV file with a
  predictor of its own, and measures what encoding loses.
- **Confidence:** published unless marked.

## Used by

- The WAV reader (`src/audio/wav.h`), and so every engine that reads WAV
  files.
- [The Audio Compression Manager](../x86/acm.md).
- Birth of the Federation's sound archives.
- Parker Brothers Classic Card Games'
  [sound effects](../../engines/hasbroclassic/games/classiccard/formats/ds.md),
  in its data viewer.
