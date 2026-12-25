# Star Wars Battlefront: how sounds are played

> **Status:** partial · **Code:** `src/engines/zero/media/sound_player.cpp`, `src/engines/zero/media/sound_space.cpp`, `src/engines/zero/media/music_player.cpp`, `src/engines/zero/swbf/map_sounds.cpp` · **Checked on:** English 1.0 · **Confidence:** confirmed unless marked

## Overview

What a name plays, how loud and from which side it's heard, which sounds
give way, the music of a battle, and what a map has to sound by itself. The
files and settings are in [sounds.md](../formats/sounds.md).

## How it works

### Choosing

A sound has one or more samples, each with a weight, or pieces of a
stream. One is taken by chance, or each in turn with `CyclePlayback`. It
starts at a random place with `RandomPlayPos`.

It isn't played (0x5f2000) if its last time is less than `PlayInterval`
ago, more or less by up to `PlayIntervalDev`, or by the chance
`PlayProbability`. A chance that fails starts the interval again too.

`GainDev` and `PitchDev` are how far each play strays, evenly, to either
side. A layered sound's layers each have a delay, in seconds, that may
stray too.

### Distance

By 0x5e87f0, with *d* metres to the listener:

| Where | Loudness |
|---|---|
| Nearer than `RollInDistance` *R* | *d* / (*R* + *k*(*R* − *d*)) |
| To `MinDistance` | 1 |
| To `MaxDistance` | (*b* − *a*) / (*b* + *k a*), where *a* is how far past the least distance it is and *b* how far the greatest is |
| From `MuteDistance` | 0 |

*k* is `RollOff` times the listener's own factor, 10 (0x5e3fdd). Nothing
was found that changes that factor *(inferred)*. Nearly all sounds have a
`RollOff` of 1 to 6, so they fade fast at first.

### Side to side

For two loudspeakers (0x5e8990), a sound's direction is measured along the
line through the listener's ears: *p* runs from 0 at the left to 1 at the
right. The left plays 1 − *p* of it and the right *p*, so ahead and behind
each plays half. There are ways of its own for headphones, surround and
four to eight loudspeakers.

A sound without a place has a `Pan` instead, which takes from the other
side only (0x5f2c10): in the middle, both play all of it.

### Movement

Unless `DopplerMode` is off, pitch is multiplied by (344 + *v*) / 344,
where *v* is how many metres nearer the sound came in a second (0x5e84c0).
At 172 or more it's left alone, as something put elsewhere.

### Too many at once

32 samples are heard at once, and 64 more may play on unheard (0x6fb0c0).
What matters most is heard, by `Priority` × `Bias` + (1 − `Bias`) ×
loudness (0x5f1d70); a sound that says neither has a priority of 1 and a
bias of 0.5.

A stream plays one piece at a time for each time a script has opened it;
the missions open their map's twice. Speech waits its turn, up to four
pieces (0x5e09e0), and the least important of more is dropped.

### Buses

A sound goes through a bus, and that through its parent, up to `root`; each
has a gain. While something plays through a bus with `AttenuateBus`, that
other one is `Attenuation` quieter, over `AttenuationLeadIn` seconds, and
comes back over `AttenuationLeadOut` (0x5ddcc0). The game has one:
`voiceover` makes `main`, which is everything else, half as loud, over
half a second.

### Sounds that change

A `SoundParameterized` sound has graphs that change its layers, as an
engine's: one takes an input, such as `Speed`, `Acceleration` or `Health`,
and gives a factor for an output, such as `Gain` or `Pitch`. Between a
graph's points it's straight, beyond them level (0x5ee620). Two inputs,
0x08aab3aa and 0xc8a9e3c6, are times since a vehicle's engine started or
stopped *(inferred)*.

### Music

A piece of music (a `mus_` chunk's) is asked for and let go by the battle.
Of those asked for, the one with the highest `Priority` plays (0x56d6c0).
Another gives way to it, over `FadeOutTime`, once it has played for
`MinPlaybackTime`. Then the new one starts, over `FadeInTime`. One that has
ended rests for `MinInactiveTime`.

Each side has three pieces for the course of a battle (0x4ffd80), chosen by
its reinforcements left, as a number or a share, and one each for victory
and defeat. The mission's script names them.

### What sounds in a map by itself

- **Regions named `soundstream <sound> <ratio>`** (0x56e300): it plays from
  the region's middle, as far as the region reaches; the least distance is
  that divided by the ratio.
- **Things of the classes `SoundAmbienceStatic` and
  `SoundAmbienceStreaming`** (0x56e200): `Sound`, `MinDistance` (1 when not
  given) and `MaxDistance` (10).
- **Regions named `soundtrigger <properties>`** (0x56c5f0), only on `hot1`:
  sounds for whoever's in them, up to six, some by how many reinforcements
  a side has.
- **Regions named `soundspace <space>`**: how the place echoes, below.

### Echoes

A `Space` names a reverb, in EAX's terms (`I3DL2`), how much of each sound goes
straight and how much round, and what's lost between two spaces. The one
whose region the listener is in applies, a twentieth of the difference at
a time (0x5f25e0). The game asks for EAX hardware for it, and without that
nothing echoes.

## In Reluva

- `SoundSettings` reads what sounds are; `SoundPlayer` plays them; and
  `sound_space.h` has the sums for places. They're mixed for two
  loudspeakers.
- `MusicPlayer` plays a battle's music, as `BattleVoices` asks
  ([battles.md](battles.md#voices-and-music)).
- The graphs' inputs are there and tested, but nothing uses them yet: they
  come with vehicles, as do the triggers with their map
  ([PLAN.md](../PLAN.md#phases)).
- `MapSounds` plays what a map has by itself. The data viewer's maps can be
  heard. Where a map has several places for one stream, the loudest play,
  as many as the stream is open for *(inferred)*.
- **Nothing echoes**, as in the original without EAX.

## Sources and checks

- **Where the facts come from:** the program, at the addresses given, and
  the settings. The settings' names were found by hashing words, many of
  them in the program's own messages.
- **How it was checked:** the unit tests `zero.unit.sounds`; and
  `reluva-tool zero sounds`, which finds what every map has by itself. The
  data viewer's output was recorded on a map with wind, and it's there.
  Nobody has compared it by ear.

## Open questions

- The names of the two inputs that are times.
- Whether anything changes the listener's factor of 10.
- Which of several places for one stream the original plays.
