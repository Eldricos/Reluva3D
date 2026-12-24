# Star Wars Battlefront: sounds (`Sound/`)

> **Status:** partial · **Code:** none yet · **Checked on:** English 1.0, `common.bnk`'s header and the start of `hot.lvl`'s · **Confidence:** inferred unless marked

## Overview

`Sound/common.bnk` holds the short sounds. The 13 `.lvl` files, one a
planet and a few shared, hold streams (music, voices, surroundings) and
the properties sounds are played with (`snd_`, `mus_` and others). All are
[`ucfb` files](ucfb.md) *(confirmed)*, whose chunks here have
[hashed names](ucfb.md#hashed-names) for tags.

## Layout

The chunks nest *(confirmed)*: a bank is 0x5e262256 (its name isn't known),
`SampleBank`, then `Info` and `Data`; the streams are `StreamList`,
`Stream`, then `Info` and `Data`. There are 31 banks, one in each nested
level of `Sound/` too, and in `core.lvl` and `shell.lvl`; only 2 of them
have a `Data`. There are 42 lists of one stream each.

`Info` isn't made of chunks. A field in it is a hashed name, 4 bytes, then
its value, 4 bytes, with no size.

### A bank

A bank's `Info`:

| Field | `common.bnk` *(confirmed)* |
|---|---|
| `Name` | Hash of `global` |
| `Format` | 2 |
| `NumSamples` | 1,554 |
| `Size` | 71,803,842 |
| `Template` | 0 |

Then `SampleInfo`, and for each sample `Sample`, its fields, and
`SampleEnd`, three names without a value: `ID` (its name's hash),
`Frequency`, `Size` in bytes, its length in samples (hash 0x1d48feef,
perhaps `SizeSamples`) and `Padding`. All 1,554 sizes are exactly two bytes a sample
*(confirmed)*, so it's 16-bit PCM.

### Streams

A stream's `Info`: `Name`, `Format` (5), `NumChannels`,
`ChannelInterleave` (4), `NumSegments`, `Size`, `NumSubstreams`,
`SubstreamInterleave`, then `SegmentInfo` and a `Sample` for each segment,
as a bank's. For two channels the
sizes are about 1.125 bytes a sample, as IMA ADPCM's would be in blocks of
36 bytes for 64 samples a channel.

## In Reluva

`UcfbReader` reads the chunks ([ucfb.md](ucfb.md)). The fields aren't read
yet: [phase 7](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** the files. The fields' names are words
  whose hash is the tag.
- **How it was checked:** the chunks, in every file; every sample's size in the bank; a stream's
  first few segments by eye. No sound has been decoded.

## Open questions

- What the banks without `Data` are for, and the properties' chunks.
- The formats' numbers, and the layout of a stream's blocks.
