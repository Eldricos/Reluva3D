# FM synthesis (OPL3)

## What it is

MIDI as a Sound Blaster or AdLib played it, on Yamaha's FM chip:
`FMSynth` in `src/audio/fm_synth.cpp`. It's what [MIDI](midi.md) plays on
when the player has given no instruments of their own.

## What Reluva supports

- General MIDI's 128 programs and the drums on keys 35 to 81.
- 18 notes at once, each on two operators. The oldest note let go of gives
  way to a new one, or else the oldest held.
- Volume, expression, pitch bend and the pedal; modulation as the chip's
  own vibrato, on or off; pan as left, middle or right, the chip having no
  more.

The OPL2's 9 voices, and the OPL3's four-operator voices and drum mode,
aren't used. A program that writes to the chip itself has no way to.

## How it works

**The chip** is [Nuked OPL3](https://github.com/nukeykt/Nuked-OPL3)
(`third_party/nuked_opl3/`), which works out each of its samples as the
real one does.

**The instruments** (`src/audio/fm_instruments.cpp`) are Reluva's own:
Windows' and Creative's sets can't be copied. So music doesn't have the
sounds a given card's driver gave it. Each was measured, and its level set
so that all play about as loud, drums apart.

**Writes.** The chip takes a write every other sample. Registers that have
their value already aren't written, or a tune that sets up every channel at its
start would have its first notes wait for some 40 ms.

**Levels.** Velocity, volume and expression each count squared, as General
MIDI recommends, added up as attenuation in the chip's steps of 0.75 dB.

## Sources and checks

- **Confidence:** published for the registers, from Yamaha's YMF262 data
  sheet; how good the instruments sound is a matter of taste.
- **Checked** by `common.unit.midi`: pitch, bends, levels, the pedal,
  voices giving way, and every instrument and drum being heard. When the
  instruments were made, each that has a pitch was measured to be within 2
  cents of it.

## Used by

- **`tilepuzzle`**, through `MidiPlayer`, unless the player has picked
  instruments of their own.
