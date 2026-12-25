# SoundFonts (`.sf2`)

## What it is

E-mu's SoundFont 2 format: recorded instruments for a sampler, the
Sound Blaster AWE32's first. Read by `src/audio/soundfont.cpp`
(`readSoundFont`) into the same form as [DLS](dls.md) files, and played as
[MIDI](midi.md) by `SampleSynth` (`src/audio/sample_synth.cpp`), which takes
either.

## What Reluva supports

- Presets, instruments and their zones, global ones included, by key and
  velocity; every zone that takes a note sounds, stereo pairs included.
- Tuning, loops, attenuation, pan, the volume and modulation envelopes,
  vibrato, and groups of notes that cut each other off.

Left out: the filter, chorus and reverb, tremolo, modulators, the
envelopes' delay and hold, loops that end when a note does, 24-bit samples,
and samples in a sound card's own memory. Compressed fonts (`.sf3`) aren't
read.

Reluva comes with no font. A player's own is used, picked in the launcher
where an engine offers the setting (`midi_instruments`,
`audio::loadInstruments`). The whole file is read as the game starts.

## The format

A RIFF file of type `sfbk` with three lists. `sdta` holds the samples, 16
bits each, in `smpl`. `pdta` holds tables:

| Table | An entry | What |
|---|---|---|
| `phdr`, `inst` | 38 and 22 bytes | a preset or an instrument: a name, and its first zone |
| `pbag`, `ibag` | 4 | a zone: its first generator |
| `pgen`, `igen` | 4 | a generator: its number and amount |
| `shdr` | 46 | a sample: name, start, end, loop, rate, key |

Each table ends with one entry more, which says where the last one stops. A
zone whose last generator isn't an instrument (or a sample) is for all the
others. An instrument's generators replace its global zone's; a preset's
are added to them. Bank 128 holds the drum kits.

## Sources and checks

- **Confidence:** published: E-mu's SoundFont Technical Specification 2.01.
- Attenuation counts for 0.4 of what's written, as E-mu's cards had it and
  other players follow *(inferred)*.
- **Checked** by `common.unit.midi` on a font built in the test, and by hand
  against FluidSynth 2.3.4 on a tune of five instruments and drums with
  TimGM6mb, its reverb and chorus off: loudness over time and the strength
  of each note went together (correlations 0.997, and 0.995 or more).

## Used by

- **`simant`**, for its music, with the player's own file.
- **`platformer`**: its games' MIDI music, on a file the player chooses
  as the engine's Music Instruments ([sound.md](../../engines/platformer/systems/sound.md)).
