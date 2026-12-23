# Environments

## What it is

`src/audio/environment.{h,cpp}`: how a place reverberates, in the terms of
Creative's Environmental Audio Extensions (EAX) 2.0: a set of levels, times
and ratios (`Environment`), and the reverb that makes them heard
(`EnvironmentReverb`).

## What Reluva supports

- **An environment's properties:** the level of all it reflects, and how
  much less of that is high; the first reflections' level and delay; the
  reverberation's level, delay, decay time and how that differs for high
  frequencies; its diffusion; what the air absorbs, and whether that limits
  the high decay; and the room's rolloff with distance. Levels are in
  hundredths of a decibel, and "high" is at 5000 Hz.
- **EAX's 26 environments**, by their numbers (`namedEnvironment`), from 0,
  the generic one, to 25, the psychotic.
- **Distance** (`reflectedGain`): what's reflected of a source falls as it
  goes farther off.
- **DirectSound 3D's buffers** are heard in an environment once an engine
  gives one (`DirectSound::setEnvironment`,
  [dsound.md](../x86/dsound.md)).
- **What's missing:** the size of an environment, which scales the other
  properties; and EAX 3's echo and modulation, which its later versions of
  a few environments have (alley, forest, mountains, underwater and the
  last three among them).

## How it works

- The sum of the sources goes through a one-pole low-pass that has the
  room's level, and its high level at 5000 Hz.
- **Reflections:** four echoes for each speaker, spread between the first
  reflection's time and the reverberation's, whose energies together come
  to the reflections' level.
- **Reverberation:** a feedback delay network of eight lines (23.3 to
  63.7 ms) after two all-passes, whose gain is 0.7 of the diffusion. Each
  line loses 60 dB over the decay time, and over the high decay time at
  5000 Hz. Its gain keeps all its energy at the reverberation's level
  however long it decays, as the documentation says of the two properties.
- **The air's limit:** the high decay time is no longer than sound takes to
  lose 60 dB to the air's absorption, at 343 m/s: 3.5 seconds as usual
  *(inferred)*.
- **Distance:** the reverberation of a source farther off starts later in
  its decay, by the time sound takes to come, so it's 60 dB less for each
  decay time of that *(inferred)*. A room rolloff factor adds
  DirectSound's own rule (min / (min + rolloff * (d - min))).

## Sources and checks

- **Where the facts come from:** what each property does, and its range, is
  from Creative's
  [Effects Extension Guide](https://svn.ict.usc.edu/svn_vh_public/trunk/lib/vhcl/openal/docs/Effects%20Extension%20Guide.pdf)
  (2006), whose reverb is EAX's. The 26 environments' values are from the
  header of the same SDK, `EFX-Util.h`. EAX 2's own properties, ranges and
  units are as a
  [book on DirectX audio](https://flylib.com/books/en/3.375.1.40/6/) lists
  them, which agree. The feedback delay network is a published design; the
  lines, echoes and gains are Reluva's own.
- That a level is of all the energy of the part it names is *(inferred)*:
  the guide says only that it stays the same as the decay time changes.
- `common.unit.mixer` ("environments") measures what a click gives: the
  reflections' and reverberation's levels, delays and decay, how high
  frequencies differ, and that each of the 26 dies away.
  `common.unit.directsound` hears a 3D buffer in one.
- **Confidence:** published, but what's marked inferred. No recording of a
  card's own reverb has been compared.

## Used by

- [DirectSound](../x86/dsound.md)'s 3D buffers, in the environment an
  engine gives. None gives one yet.
