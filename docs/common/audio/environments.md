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
- **Its size** (`resized`): 1 to 100 metres. A bigger place's decay time
  and delays are longer in proportion, and its levels lower; each of the
  five can be left as it is.
- **EAX 1.0's environments** (`SimpleEnvironment`): the same 26, each with
  a volume, a decay time and a damping, which is the ratio of the high
  decay time to the low.
- **A source's own properties** (`EnvironmentSource`, `sendsOf`): distance
  and the way it points; obstruction, by something in the same place, which
  muffles the direct sound; occlusion, by a wall between two places, which
  muffles what's reflected too; what the air takes; and corrections to the
  direct sound and the reflected.
- **DirectSound 3D's buffers** are heard in an environment once the program
  sets one by EAX 2.0's property sets, or an engine gives one
  (`DirectSound::setEnvironment`, [dsound.md](../x86/dsound.md)).
- **What's missing:** the colour of places of about 2 metres or less, which
  the lines' lengths would have to follow; EAX 1.0's reverb mix, which sets
  how much of a source is reflected whatever its distance; and EAX 3's echo and modulation, which its later versions of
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
- **Size:** the reflections fall 6 dB for each doubling, and the
  reverberation 12 dB, or 18 if the decay time is left alone: its energy
  goes as the decay time over the volume. The documentation says only that
  they fall *(inferred)*.
- **EAX 1.0's volume** is taken beside the named environment's own, at
  which the two versions of it are as loud *(inferred)*.
- **Distance:** the reverberation of a source farther off starts later in
  its decay, by the time sound takes to come, so it's 60 dB less for each
  decay time of that *(inferred)*. It's counted from the minimum distance,
  times the direct sound's rolloff factor. A room rolloff factor adds
  DirectSound's own rule (min / (min + rolloff * (d - min))).
- **Direction:** a source with a cone gives the room the power it sends all
  round, and high frequencies as their own outside volume has it.
- **Obstruction and occlusion** are what's lost at 5000 Hz. Low frequencies
  lose that times the low ratio, and what's left of it is a one-pole
  low-pass. The reflected loses the occlusion times the room ratio besides.
- **The air** takes its absorption for each metre past the minimum
  distance, where the environment's own levels are given.
- Neither the direct sound nor the reflected is ever louder than the source
  is by itself.

## Sources and checks

- **Where the facts come from:** what each property does, its range, units
  and default, and EAX 1.0's presets, are from Creative's *Environmental
  Audio eXtensions* (1998) and *Environmental Audio Extensions: EAX 2.0*
  (1999), as the
  [kX project](https://github.com/kxproject/kx-audio-driver-documentation)
  keeps them. Where the 2.0 guide's names for the size's flags are mixed
  up, Creative's `eax.h` of July 1999 says which is which. The later
  [Effects Extension Guide](https://svn.ict.usc.edu/svn_vh_public/trunk/lib/vhcl/openal/docs/Effects%20Extension%20Guide.pdf)
  (2006), whose reverb is EAX's, agrees. The 26 environments' values and
  sizes are from the header of the same SDK, `EFX-Util.h`; the auditorium
  EAX 2.0's documentation sets as an example has the same. The feedback delay network is a published design; the
  lines, echoes and gains are Reluva's own.
- That a level is of all the energy of the part it names is *(inferred)*:
  the guide says only that it stays the same as the decay time changes.
- `common.unit.mixer` ("environments") measures what a click gives: the
  reflections' and reverberation's levels, delays and decay, how high
  frequencies differ, and that each of the 26 dies away; "environment
  sources" what each of a source's properties takes; and "environment
  sizes" the scaling, and EAX 1.0's environments.
  `common.unit.directsound` hears a 3D buffer in one.
- **Confidence:** published, but what's marked inferred. No recording of a
  card's own reverb has been compared.

## Used by

- [DirectSound](../x86/dsound.md)'s 3D buffers, in the environment the
  program sets. It can only on a card with hardware buffers, which
  only `nfs` offers, whose games don't use EAX.
