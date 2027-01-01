# Windows MIDI output

## What it is

`src/emulation/x86/midi_out.{h,cpp}`: WINMM's `midiOut` and `midiStream`
functions for the [x86 emulator](README.md), playing on Reluva's MIDI
synthesizer ([general-midi.md](../audio/general-midi.md)).

## What Reluva supports

- **One device**, "Reluva MIDI synthesizer", as number 0 and as the MIDI
  mapper, which any number of programs' handles may have open. A host asks
  for it by giving `MediaLibraries::Machine` a `midiMixer`, and may give it
  other instruments than Reluva's own: the player's *MIDI Synthesizer*,
  OPL3 FM voices among them ([general-midi.md](../audio/general-midi.md)). Without a mixer, WINMM has no MIDI
  device, and the program plays its music another way or not at all.
- **`midiOut`:** short messages (running status too), long ones, reset,
  volume left and right, capabilities, and the headers' preparing.
- **`midiStream`:** buffers of timed events one after another, tempo,
  time division (ticks a quarter note or SMPTE's), callbacks asked for by an
  event, pause, restart, stop, and the position in milliseconds, ticks or
  song pointer.
- **Telling the program**, by function, window message or event, as for
  [wave output](wave-out.md).
- **Not done:** caching patches (the device says it has no use for it),
  `midiConnect`, callbacks to a thread's message queue, and MIDI in, which
  has no devices.

Streams need a process with host threads. `midiOut` alone doesn't: its
callbacks are then made at once.

## How it works

A thread of the process plays each stream event when its time comes by the
process's clock, and makes the callbacks. It gives the synthesizer the
time the event was due, not when it got to it, so the sound is as even as the
program wrote it.

- A buffer is given back once its last event has played.
- A stream with nothing left to play stands still, and the next buffer's
  times count from its last event *(inferred)*. A program late with a buffer
  has its music wait for it, not hurry to catch up.
- The time division is only taken while the stream is stopped, as Microsoft
  says; the tempo at any time.
- A stop or reset lets every note go and lifts the pedals. Programs and
  controllers stay.

`src/emulation/x86/multimedia_device.{h,cpp}` has the callbacks, shared with
wave output.

## Sources and checks

- **Where the facts come from:** Microsoft's documentation of the functions,
  and the structures and constants in `mmeapi.h` (Windows SDK 10.0.22621).
- **How it was checked:** `testMidiOut` (`common.unit.windows`) on host
  threads: a stream with a change of tempo, the order the program is told
  in, a buffer cut short, and one handed back by a stop. And
  `common.unit.midi_out`, on a clock the test
  moves: notes sent one at a time heard at once, at the volume set; a
  stream's notes and callbacks within two milliseconds of their times,
  through a pause; buffers given back by a stop; and a PC with no device.
- **Confidence:** published, but no game has been run on it.

## Used by

- [MCI's](mci.md) `sequencer` plays MIDI files by itself, not through this.
- No engine yet.
