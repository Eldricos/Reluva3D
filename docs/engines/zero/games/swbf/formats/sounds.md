# Star Wars Battlefront: sounds (`Sound/`)

> **Status:** decoded · **Code:** `src/engines/zero/formats/packs.cpp`, `src/engines/zero/media/sound_settings.cpp` · **Checked on:** English 1.0, every bank and stream · **Confidence:** confirmed unless marked

## Overview

`Sound/common.bnk` holds the short sounds. The 13 `.lvl` files, one a
planet and a few shared, hold streams (music, voices, surroundings) and
the properties sounds are played with (`snd_`, `mus_` and others). All are
[`ucfb` files](ucfb.md), whose chunks here have
[hashed names](ucfb.md#hashed-names) for tags.

## Layout

The chunks nest: a bank is 0x5e262256 (its name isn't known),
`SampleBank`, then `Info` and `Data`; the streams are `StreamList`,
`Stream`, then `Info` and `Data`. There are 31 banks, one in each nested
level of `Sound/` too, and in `core.lvl` and `shell.lvl`. Only
`common.bnk` and `core.lvl`'s 6 samples have a `Data`: the others only list
which of `common.bnk`'s samples a map needs in one era. There are 42 lists of one stream each.

`Info` isn't made of chunks. A field in it is a hashed name, 4 bytes, then
its value, 4 bytes, with no size.

### A bank

A bank's `Info`:

| Field | `common.bnk` |
|---|---|
| `Name` | Hash of `global` |
| `Format` | 2 |
| `NumSamples` | 1,554 |
| `Size` | 71,803,842 |
| `Template` | 0 |

Then `SampleInfo`, and for each sample `Sample`, its fields, and
`SampleEnd`, three names without a value: `ID` (its name's hash),
`Frequency`, `Size` in bytes, its length in samples (hash 0x1d48feef,
perhaps `SizeSamples`) and `Padding`, the bytes after it. A sample is two
bytes: 16-bit PCM *(inferred)*, by its size and how smoothly it goes.

Six samples have an `Alias`, another one's name, and are that one's data
under a second name (0x5e17ab). They still give their size, but take no
room in `Data`.

### Streams

A stream's `Info`: `Name`, `Format` (5), `NumChannels`,
`ChannelInterleave` (4), `NumSegments`, `Size`, `NumSubstreams`,
`SubstreamInterleave`, then `SegmentInfo` and a `Sample` for each segment,
as a bank's. A segment's length in samples is rounded up, by less than
65,536. The sound is IMA ADPCM *(inferred)*, in blocks of 36 bytes a
channel for 64 samples. A block starts with 4 bytes for each channel (its
first sample, and the step's place in the table), then has 32 for each, 4
at a time in turn.

The 42 streams are music (two channels), what's said (`cw.lvl` and
`gcw.lvl`, one channel), and each planet's
surroundings.

### What plays (`snd_`)

`snd_` chunks, laid out as [settings](worlds.md#settings-sky_-prp_-bnd_), say
what a name plays. How each of these is used is in
[sound.md](../systems/sound.md).

| Setting | Is |
|---|---|
| `SoundProperties` | A sound: one of its `SampleList`'s |
| `SoundStreamProperties`, `SoundStream` | A piece of a `Stream`, one of its `SegmentList`'s |
| `SoundLayered` | Several at once: `Layer` gives a name, a sound, and its delay and how far that strays |
| `SoundParameterized` | A `SoundLayered` whose layers change by graphs: `ParameterGraph` gives an input, a graph and an output |
| `ParameterGraph` | A graph, by its `ControlPoint`s |
| `Bus` | What sounds go through |
| `Space`, and one with the hash 0xabd36816 | How a place echoes, and the reverb it names |

A nested level of a planet's file, such as `nab1gcw`, has the settings for
one map in one era. The same names are other sounds in another.

A sound's settings, each kept from the one it names in `Inherit` unless it
has its own:

| Setting | Meaning | When not given |
|---|---|---|
| `Gain`, `GainDev` | Loudness, and how far it strays | 1, 0 |
| `Pitch`, `PitchDev` | A factor of its speed | 1, 0 |
| `Pan` | -1 at the left to 1 at the right | 0 |
| `Mode3D` | It has a place | 0 |
| `MinDistance`, `MaxDistance`, `MuteDistance`, `RollOff`, `RollInDistance` | How it fades with distance | 0, 1, 1, 0, 0 |
| `DopplerMode` | Its pitch follows its movement | 1 |
| `Looping`, `CyclePlayback`, `RandomPlayPos` | It repeats; its samples come in turn; it starts anywhere | 0 |
| `PlayInterval`, `PlayIntervalDev`, `PlayProbability` | How seldom it's played | 0, 0, 1 |
| `Priority`, `Bias` | What gives way when there are too many | 1, 0.5 |
| `ReverbGain` | How much of it echoes | Not worked out |
| `Bus`, `Stream` | Where it goes through, and comes from | none |

The player's volumes are those of the buses `music`; `soundfx`, `ambience`
and `shellfx`; `voiceover`; and `root`, the last one, for all of it
(0x56aed0). `root` is the program's own: no file has it.

### Music (`mus_`)

`Music`, 210 in all: `SoundStream`, `Priority`, `FadeInTime`,
`FadeOutTime`, `MinPlaybackTime` and `MinInactiveTime`, all in seconds.

### Footsteps and hits (`ffx_`)

Which sound a body makes on each ground. They're with a map's sounds, under
the same map and era. Every value is a name's hash. Read at 0x573e90:

| Setting | What |
|---|---|
| `FoleyFXSoldier` | One kind of body on one ground: its `Name`, its `Class`, and a sound for each of `FootstepLeftWalk`, `FootstepRightWalk`, the same with `Run` and `Stop`, `Jump`, `Land`, `Roll`, `Prone`, `Squat`, `Stand` and `BodyFall` |
| `FoleyFXGroup` | A ground: its `Name` and, in each `FoleyFX`, one of those bodies |
| `FoleyFXWalker`, `FoleyFXImpact` | Walkers' feet, and hits; not used yet |

A soldier's class is one by its `FoleyFXClass`. A body without a `Class` is
for those the ground has none for (0x5744c0). The ground is the
`FoleyFXGroup` of what's stood on, `metal_foley` or `stone_foley`, and the
map's own is `terrain_foley`.

## In Reluva

`findPacks` lists what a file has, `loadPackSound` decodes it, `SoundSettings` reads
the settings and `Foley` the bodies'.

## Sources and checks

- **Where the facts come from:** the files, and the program at the
  addresses given. The fields' names are words whose hash is the tag, many
  of them in the program's own messages.
- **How it was checked:** `reluva-tool zero sounds` decodes all 1,560
  samples (24 minutes) and all 1,270 pieces of streams (4 hours 15
  minutes), each as long as its list says. Of the menus' streams 27 and of
  the bank 57 sounds were compared sample by sample with the next: they
  follow closely (0.94 on the whole, where noise would give 0). Nobody has
  compared them by ear.
- **The settings name 72 samples and pieces that are nowhere, or in the
  other era's file**, and a layer and a parent that are nowhere. Reluva
  plays nothing for them.

## Open questions

- The formats' numbers.
- What a name that leads nowhere does in the original.
