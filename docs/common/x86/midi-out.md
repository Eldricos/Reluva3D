# Windows MIDI output

## What it is

`src/emulation/x86/midi_out.cpp` (`x86::MidiOut`): WINMM's `midiOut` and
`midiStream` functions for programs in the [x86 emulator](README.md),
playing on one of Reluva's [synthesizers](../audio/midi.md). An engine
makes one, before the program is loaded, for a game that should find a
MIDI device; without it a program is told there's none.

## What Reluva supports

- **One device,** number 0, and the MIDI Mapper (-1), which plays on it.
  Its synthesizer is the [FM one](../audio/fm.md) unless the engine gives
  another, such as one with a [SoundFont](../audio/soundfont.md).
- **Messages:** `midiOutShortMsg`, and `midiOutLongMsg`, of which only
  General MIDI's "on" message does anything (every channel as at the
  start). `midiOutReset` lets go of every note.
- **Streams:** `midiStreamOut`'s buffers of short messages, tempos and
  long messages, one after another; `midiStreamRestart`, `midiStreamPause`
  and `midiStreamStop`; the time division (ticks a quarter note, or SMPTE
  frames) and tempo; the position in ticks or milliseconds. Streams need
  host threads.
- **Telling the program,** by function, window message or event: opened,
  closed, a buffer done, and an event with `MEVT_F_CALLBACK` reached.
- **The volume,** left and right, one for every open device.
- **Not supported:** MIDI input (there are no devices), `midiConnect`,
  and custom instruments: `midiOutCachePatches` says it isn't.

## How it works

A stream's events are copied as they're given, and played on the audio
thread, each at its own frame. What's done is told by a thread of the
process's own, as for [wave output](wave-out.md): the audio thread never
runs the program. A message sent by itself sounds from the next piece of
sound the system asks for.

## Sources and checks

- **Where the facts come from:** Microsoft's multimedia documentation, and
  the constants of its `windows-sys` bindings.
- `testMidiOut` (`common.unit.windows`) has a synthesizer that writes down
  what it's sent, and checks the frame each note of a stream starts and
  ends at across a change of tempo, the position, the order the program is
  told in, a buffer cut short, and one handed back by a stop.
- **Confidence:** published.

## Used by

- [MCI's](mci.md) `sequencer` plays MIDI files by itself, not through this.
- No engine yet.
