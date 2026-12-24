# Star Wars Battlefront: sounds (`Sound/`)

> **Status:** partial · **Code:** none yet · **Checked on:** English 1.0, `common.bnk`'s header and the start of `hot.lvl`'s · **Confidence:** inferred unless marked

## Overview

`Sound/common.bnk` holds the short sounds. The 13 `.lvl` files, one a
planet and a few shared, hold streams (music, voices, surroundings) and
the properties sounds are played with (`snd_`, `mus_` and others). All are
[`ucfb` files](ucfb.md) *(confirmed)*, whose chunks here have
[hashed names](ucfb.md#hashed-names) for tags.

## Layout

A field is a hashed name, 4 bytes, then its value, 4 bytes, with no size.

### A bank

A `SampleBank` chunk, holding an `Info` chunk and the samples' data:

| Field | `common.bnk` *(confirmed)* |
|---|---|
| `Name` | Hash of `global` |
| `Format` | 2 |
| `NumSamples` | 1,554 |
| `Size` | 71,803,842 |

Then for each sample a `Sample`: `ID` (its name's hash), `Frequency`,
`Size` in bytes, its length in samples (the name isn't known, hash
0x1d48feef) and `Padding`. All 1,554 sizes are exactly two bytes a sample
*(confirmed)*, so it's 16-bit PCM.

### Streams

A `StreamList` chunk holds a `Stream`, with an `Info` like a bank's:
`Name`, `Format` (5), `NumChannels`, `NumSegments`, `Size`,
`NumSubstreams`, and a `Sample` for each segment. For two channels the
sizes are about 1.125 bytes a sample, as IMA ADPCM's would be in blocks of
36 bytes for 64 samples a channel.

## In Reluva

Not read yet: [phase 7](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** the files. The fields' names are words
  whose hash is the tag.
- **How it was checked:** every sample's size in the bank; a stream's
  first few segments by eye. No sound has been decoded.

## Open questions

- The fields without a name, and the properties' chunks.
- The formats' numbers, and the layout of a stream's blocks.
