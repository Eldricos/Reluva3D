# FM synthesis (OPL3)

## What it is

MIDI as a Sound Blaster or AdLib played it, on Yamaha's FM chip:
`FMSynth` in `src/audio/fm_synth.cpp`. It's what [MIDI](midi.md) plays on
when the player has given no instruments of their own.

The chip itself is `OplChip` in `src/audio/opl_chip.cpp`, for a game whose
own driver writes to its registers.

## What Reluva supports

- General MIDI's 128 programs and the drums on keys 35 to 81.
- 18 notes at once, each on two operators. The oldest note let go of gives
  way to a new one, or else the oldest held.
- Volume, expression, pitch bend and the pedal; modulation as the chip's
  own vibrato, on or off; pan as left, middle or right, the chip having no
  more.

The OPL2's 9 voices, and the OPL3's four-operator voices and drum mode,
aren't used by `FMSynth`. A game that writes to `OplChip` can have them.

## How it works

**The chip** is [Nuked OPL3](https://github.com/nukeykt/Nuked-OPL3)
(`third_party/nuked_opl3/`), which works out each of its samples as the
real one does. `OplChip` can be an OPL3 or an OPL2, as AdLib's cards have,
whose registers mean the same to it. Writes made together take effect one
after another, a moment apart; the time a real chip needs between two is up
to the game's driver.

**The instruments** (`src/audio/fm_instruments.cpp`) are Reluva's own:
Windows' and Creative's sets can't be copied. So music doesn't have the
sounds a given card's driver gave it. Each was measured, and its level set
so that all play about as loud, drums apart.

**Levels.** Velocity, volume and expression each count squared, as General
MIDI recommends, added up as attenuation in the chip's steps of 0.75 dB.

## Sources and checks

- **Confidence:** published for the registers, from Yamaha's YMF262 data
  sheet; how good the instruments sound is a matter of taste.
- **Checked** by `common.unit.midi`: a note written to the chip itself;
  `FMSynth`'s pitch, bends, levels, the pedal, voices giving way, and every
  instrument and drum being heard. When the instruments were made, each
  that has a pitch was measured to be within 2 cents of it.

## Used by

- `MidiPlayer`, where an engine asks for it. No engine does yet.
- **`carmen`**: `OplChip`, for Carmen Sandiego's tunes by
  [its own driver](../../engines/carmen/systems/sound.md#the-fm-chips-driver).
