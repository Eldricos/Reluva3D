# The mixer functions

## What it is

`src/emulation/x86/mixer_device.cpp`: WINMM's mixer functions
(`mixerOpen`, `mixerGetLineInfoA`, `mixerGetLineControlsA`,
`mixerSetControlDetails` and the others), by which a program finds a sound
card's volume controls and moves them, for programs run in the
[x86 emulator](README.md). And `sound_lines.h`: those volumes, which the
other sound devices share.

## What Reluva supports

- **One mixer**, on a machine that has any sound: a destination, the
  speakers, and what comes into it: waves, where the machine has them,
  the MIDI synthesizer, where it has one, and the CD.
- Lines found by number, ID, component type or target type (by its type
  alone); each has a volume (two channels, or both at once) and a mute.
- **One set of volumes:** `waveOutSetVolume`, `midiOutSetVolume`,
  `auxSetVolume` and the mixer move the same ones. The wave line carries
  `waveOut`, DirectSound, A3D, PlaySound and MCI's waves and movies; the
  MIDI line `midiOut` and MCI's sequencer.
- They are the program's own. The player's volume settings and the
  computer's volume are never touched, and apply after them.
- A window given to `mixerOpen` is told of each change
  (`MM_MIXM_CONTROL_CHANGE`, and `MM_MIXM_LINE_CHANGE` for a mute).
- **Not supported:** recording lines, and other controls (bass, treble,
  meters).

## Sources and checks

- **Where the facts come from:** Microsoft's documentation of the mixer
  functions and their structures; the numbers are the Windows SDK's
  `mmeapi.h`.
- That DirectSound's output goes through the wave line's volume, as on a
  card of the time *(inferred)*. Which lines there are, their order, IDs
  and names are Reluva's own.
- `common.unit.mci`'s "mixer" case finds each line and control, sets a
  volume and hears it, reads it back by the other functions, mutes, and
  gets the messages.
- No game that uses them has been tried.
- **Confidence:** published unless marked.

## Used by

- Every program given [the media libraries](media-libraries.md).
