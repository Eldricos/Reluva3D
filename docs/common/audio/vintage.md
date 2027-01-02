# Vintage sound

## What it is

The whole of a game's mix as an old sound card's output stage made it
sound, on its way to the player's speakers: the DAC's 8-bit steps, the
output filter taking the highs away, a little hiss, and for a mono card
both sides the same. A character to choose for the sound of the time, not
an emulation of a card: Reluva's own emulated cards
([Sound Blaster](../pc/sound-blaster.md)) play what the game sends, and
this is put on after everything is mixed.

- `src/audio/vintage.h`: `Vintage`, a character; `vintageCharacters()`;
  `VintageStage`, one at work on a stream.
- `Mixer::setVintage`: the stage on the mix.

## What Reluva supports

- **The choice:** *Vintage Sound* (`sound_character`), under Advanced for
  every game, as `audio::GameAudio` starts its sound: Off (`off`, the
  default) or one of these.

| Character (`sound_character`) | Sides | DAC | Filter corner | Hiss (below full scale) |
|---|---|---|---|---|
| Like a Sound Blaster 2.0 (`sb20`) | one | 8 bits | 6,000 Hz | 56 dB |
| Like a Sound Blaster Pro (`sbpro`) | two | 8 bits | 8,000 Hz | 60 dB |
| Like a Sound Blaster 16 (`sb16`) | two | 16 bits | 16,000 Hz | 72 dB |

- **In order:** the two sides averaged for a mono card; each sample
  clipped to 16 bits and cut to the DAC's step (its low bits dropped, so
  towards the step below, as a DAC fed the top bits plays); two one-pole
  low-pass filters one after the other at the corner, 12 dB an octave
  above it; then the hiss, white, even between its level and its
  negative. It comes after the volumes and the balance, and before
  surround's decoder.
- **The same every run:** the hiss comes from a generator of its own,
  seeded the same each time the character is set.
- **Not there:** the cards' own clicks and the noise of a PC's insides,
  a real filter's exact shape, and any change in how loud it is.

## How it works

`Mixer::mix` mixes every sound into its 32-bit accumulator, applies the
balance, and then, with a character set, passes the accumulator to its
`VintageStage` before clamping it to 16 bits. The stage keeps its
filters' state and its generator from one call to the next, under the
mixer's lock. Each filter is `y += a (x - y)`, with
`a = 1 - exp(-2π f / rate)` at the mixer's output rate.

## Sources and checks

- **Where the facts come from:** that the Sound Blaster 1.x and 2.0
  played mono, 8-bit samples, the Pro 8-bit stereo, and the 16 16-bit
  stereo, is the cards' well-known design *(published)*. Every number of
  the filters and the hiss is *(guessed)*, at what such a card sounds
  like, from no measurement of one: no card's output was recorded here.
- **Confidence:** Reluva's own stage, with guessed numbers.
- `tests/common/vintage.cpp` (`common.unit.vintage`), through a Mixer as
  a game's sound is:
  - Off leaves the mix as it is, and each character changes it;
  - an 8-bit DAC's step: 1000 heard as 768, and 16 bits keeps it;
  - the filter: a 15,000 Hz tone under a quarter of a 300 Hz one's level;
  - one side for both on the mono card, apart on the others;
  - hiss over silence within its level, the same twice;
  - the setting through `GameAudio`, and the launcher's row.
- Not checked: how it sounds beside a real card's.

## Used by

- `src/audio/game_audio.cpp`, so every engine that starts its sound with
  `GameAudio`;
- `src/gui/launcher_settings.cpp`: the row.
