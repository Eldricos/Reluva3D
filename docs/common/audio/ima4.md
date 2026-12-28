# IMA 4:1 sound

## What it is

Apple's packing of the IMA/DVI ADPCM standard (`ima4`), in QuickTime movies
and AIFF-C files. Reluva decodes it in `src/audio/ima4.cpp`
(`reluva::audio::decodeIma4`), with the standard's arithmetic in
`src/audio/ima.h`, which WAV files' own packing also uses.

## What Reluva supports

Any number of channels. Output: 16-bit samples, interleaved.

## The format

- Packets of 34 bytes hold 64 samples of one channel; the channels take
  turns.
- A packet starts with 16 bits, big-endian: the running sample's top 9
  bits, and the step index in the low 7. Then the 4-bit codes, the low half
  of each byte first.
- **The header is used only if it says something new.** Where its step
  index is the one the last packet ended with, and its sample is within
  127 of the last one, the decoder runs on from its own, more exact
  sample *(from the code, 0x669160e0 in QuickTime 4.0.3's
  `QuickTime.qts`)*. So a sound has to be decoded in one go, across
  QuickTime's chunks.

## Sources and checks

- **Where the facts come from:** MultimediaWiki's "Apple QuickTime IMA
  ADPCM", the IMA's published recommendation for the arithmetic, and
  QuickTime's own decoder for the header's rule.
- **How it was checked:** all 254 such sounds on The Crystal Key's CDs decode to the
  samples FFmpeg gives. `common.unit.audio` decodes packets made in
  code, one with a header to pass over.
- **Confidence:** published unless marked.

## Used by

- **`ishell`**: The Crystal Key's sounds
  ([its README](../../engines/ishell/games/crystalkey/README.md)).
