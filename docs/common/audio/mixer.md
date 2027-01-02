# The mixer

## What it is

`src/audio/mixer.{h,cpp}` (`reluva::audio::Mixer`) mixes the sounds every
engine plays: each a channel with its volume, pan and rate, under the
player's master volume and the music, speech and effects volumes. This
page describes how a game's sound starts, and what the mixer can do to a
sound on its way: filters, reverb and muffling.

## What Reluva supports

- **One start for every game** (`audio/game_audio.h`,
  `audio::GameAudio`): a mixer at the system's rate with the player's
  settings every game has (*Master Volume*, *Music Volume*, *Speech
  Volume*, *Effects Volume*, *Surround*, *Resampling*), its output started, and stopped
  before the mixer goes. Without an audio device the game plays unheard,
  on the same mixer. Every engine starts its sound this way.
- **Two volumes of each type** multiply: the game's
  (`setTypeVolume`, what its own menus set) and the player's
  (`setPlayerVolume`), each 0 to twice as recorded, over the sound's own
  and under the master volume. So a game's menu moving its music keeps
  the player's share of it.
- **Surround** sends the stereo mix through the Pro Logic decoder model
  ([prologic.h](../../../src/audio/prologic.h)): to 6 channels where the
  device has 6 or more, 4 where it has 4 or 5, stereo otherwise; or folded
  back to stereo for headphones.
- **Resampling** (`setResampling`, `audio/resample.h`): how a sound is
  heard between its samples when it plays at another rate than it was
  made at. *Default* (`default`) keeps each as it is: the mixer's sounds,
  streams and queues on a line between each two samples, and DirectSound's
  buffers ([dsound.md](../x86/dsound.md)) at the sample before, as its mix
  has always been. Chosen, it's the same for all of them, the emulated
  card's mix told before each read (`OutputStream::resample`): *Nearest
  Sample* (`nearest`), the harshest, with the most images of the sound
  above its own band; *Linear* (`linear`); or *Cubic* (`cubic`), a
  Catmull-Rom curve through four samples, whose images are weaker than a
  line's. At a loop's start and end the curve goes round the loop; at a
  sound's ends, the end sample is held. A queue holds what's left of it
  only, so the curve's first sample is the start held. Other resamplers
  are their own: the tracker's, the FM synthesizer's, ACM's and Need for
  Speed's own sound.
- **Filters** (`setFilter`): a 2nd-order Butterworth low-pass or
  high-pass on a sound, at a cutoff clamped to 20 Hz up to half the
  output rate; one filter a sound, so a high-pass takes a low-pass's
  place.
- **Reverb** (`setReverb`): a Schroeder reverb on a sound, with how much
  of it is wet, the time for its tail to fall 60 dB, the cutoff its wet
  sound is damped at, a pre-delay, and how long it goes on through
  silence once the sound has ended (not looping), its echoes dying away.
  It's built as Miles' reverb filter (`Reverb3.flt`) does it.
- **Muffling** (`setMuffle`): 0 (as recorded) to 1, a one-pole low-pass
  whose cutoff falls from 20,000 Hz to about a kilohertz, for a sound
  heard through a wall.
- **Vintage sound** (`setVintage`): an old card's output stage on the
  whole mix, last ([vintage.md](vintage.md)).

## How it works

The reverb is fed what the sound mixes once its volume and pan are on,
its two sides summed (a sound in the middle twice as strongly as one at a
side), delayed, low-passed at the damping, then through four combs side
by side (29.7, 37.1, 41.1 and 43.7 ms, each fed back at 0.001^(its delay
/ the reverb's time), so its echoes fall 60 dB over that time), then two
all-passes in turn (5 ms and 1.7 ms, gain 0.7), the second fed a quarter
of the first's output on the left and 0.15 of it on the right. Out comes
the dry sound less the wet's share, and the wet.

A sound with a reverb tail plays on for the tail's length once its data
has run out, so the echoes die away rather than stop.

## Sources and checks

- **Where the facts come from:** the Butterworth and Schroeder designs
  are published, and the cubic is Keys' cubic convolution at a = -1/2
  (R. Keys, "Cubic convolution interpolation for digital image
  processing", IEEE Transactions on Acoustics, Speech and Signal
  Processing, 1981), exact for a parabola; the reverb's lines and gains are Miles' reverb filter's,
  as read from The Fallen's audio driver for the Unreal engine
  ([sound.md](../../engines/unreal/games/ds9fallen/systems/sound.md)).
- **How it was checked:** the unit tests (`common.unit.mixer`, its
  "filters" test among them). `common.unit.game_audio` starts a game's
  sound on a device whose output it pulls by hand: each type at the
  player's volume times the master and the game's own, stopped once
  whether by `stop()` or as it goes, unheard without a device, and Pro
  Logic opening 6 channels on a 6-channel device, headphones 2, and the
  resampling chosen or left to each sound. Its "resampling" test plays a
  parabola's samples at half the output's rate through a sound, a stream
  and a queue: each choice's value halfway, and a line where none was
  chosen; `common.unit.directsound`'s the same for a buffer, the nearest
  where none was chosen.
- **Not checked:** how it sounds in a game, by ear.
- **Confidence:** published; the reverb's lines from the code.

## Used by

- **`unreal`**: The Fallen's sounds, filtered and reverberated as its
  audio driver does
  ([sound.md](../../engines/unreal/games/ds9fallen/systems/sound.md)).
