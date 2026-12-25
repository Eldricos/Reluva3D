# Star Wars Battlefront: sounds (`Sound/`)

> **Status:** partial · **Code:** `src/engines/zero/formats/packs.cpp`, `src/engines/zero/media/sound_player.cpp` · **Checked on:** English 1.0, `common.bnk`, `shell.lvl`'s sounds and the start of `hot.lvl`'s · **Confidence:** inferred unless marked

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
sizes are about 1.125 bytes a sample: IMA ADPCM, in blocks of 36 bytes a
channel for 64 samples. A block starts with 4 bytes for each channel (its
first sample, and the step's place in the table), then has 32 for each, 4
at a time in turn.

### What plays (`snd_`)

`snd_` chunks, laid out as [settings](worlds.md#settings-sky_-prp_-bnd_), say
what a name plays. The ones the menus use:

| Setting | Is |
|---|---|
| `SoundProperties` | A sound: one of its `SampleList` |
| `SoundStreamProperties` | A piece of a `Stream`, from its `SegmentList` |
| `SoundLayered` | Several at once |

Each has a `Name`, and may have `Inherit` (another to start from), `Gain`,
`Pitch`, how far each may stray by chance (`GainDev`, `PitchDev`), `Pan`,
`Looping` and `Bus`. A `Bus` has a gain and a parent, up to the last one.
The player's volumes are those of the buses `music`; `soundfx`, `ambience`
and `shellfx`; `voiceover`; and the last one for all of it (0x56aed0)
*(confirmed)*.

## In Reluva

`findPacks` lists what a file has, and `SoundPlayer` plays it by the
scripts' names. So far it's only the menus' and the loading screen's
sounds; the rest is [phase 7](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** the files. The fields' names are words
  whose hash is the tag.
- **How it was checked:** the chunks, in every file; every sample's size in the bank; a stream's
  first few segments by eye. Of the menus' streams 27 and of
  the bank 57 sounds were decoded and each sample compared with the next:
  they follow closely (0.94 on the whole, where noise would give 0).
  Nobody has compared them by ear.

## Open questions

- What the banks without `Data` are for, and the properties' chunks.
- The formats' numbers, and the layout of a stream's blocks.
