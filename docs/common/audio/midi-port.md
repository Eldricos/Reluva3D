# MIDI to the computer's outputs

## What it is

A game's MIDI music sent out of Reluva, to a MIDI output of the player's
computer: a synthesizer program (FluidSynth, Munt, Windows' own GS
synthesizer, a Mac's IAC bus to a DAW), or a device wired to it, a
Roland MT-32 or SC-55 on a USB MIDI cable say. Each system's own MIDI
API reaches them:

- `src/audio/midi_port.h`: `MidiPort`, an output; `host_midi::outputs()`
  and `host_midi::open()`; `portInstruments()`, the instruments that are
  a port's.
- `midi_port_alsa.cpp` on Linux, `midi_port_coremidi.cpp` on macOS,
  `midi_port_winmm.cpp` on Windows: the back ends.

## What Reluva supports

- **The choice:** *MIDI Synthesizer* (`midi_synth`) `port`, *A MIDI Output
  of This Computer*, offered where the computer has one. *MIDI Output*
  (`midi_port`) names it, as its system does; unset, the first there is.
  An output that's gone, or won't open, plays the engine's own choice
  instead, and the game says why as it starts
  ([general-midi.md](general-midi.md)).
- **What reaches it:** what [every hosted API](general-midi.md) sends:
  midiOut's messages and exclusives, MCI's songs in Windows 3.1 and in
  Win32, and the DOS machine's MPU-401. Each goes out at its time, as
  Reluva's own synthesizer would have played it. A program's exclusive
  buffer is sent to its F7, not past it. DirectMusic's music stays on
  Reluva's set: it plays the game's own DLS instruments, which a device
  hasn't.
- **Stopping:** a reset (midiOutReset, say) and the synthesizer's end
  send every channel All Sound Off, Reset All Controllers and All
  Notes Off, as a device keeps a note until it's told otherwise.
- **Not applied:** the game's MIDI volume (midiOutSetVolume, the mixer's
  music volume) and the Game Speed's pitch: the device's own volume is
  the one heard. A game's sound and its music may drift apart by the
  sound's buffer, as the music leaves when the mixer asks for sound.
- **The systems:**
  - **Linux:** ALSA's sequencer: each port another client offers for
    writing, named "client: port". Reluva makes a port of its own,
    "Reluva", connects it to the one chosen and sends to it directly.
    `libasound.so.2` is loaded when first asked for; without it, or built
    without ALSA's headers, there are no outputs.
  - **macOS:** CoreMIDI's destinations, by their display names; an
    exclusive goes in packets of 256 bytes.
  - **Windows:** the multimedia API's MIDI out devices, by their names.
    An exclusive is sent in one buffer and waited for, two seconds at
    most.

## How it works

`MidiInstruments::port()` says instruments are a port's.
`GeneralMidiSynth` takes its messages as before, and on its audio read
sends those due to the port instead of playing them, and fills the read
with silence. ALSA's messages are made into sequencer events by its own
encoder (`snd_midi_event_encode`) and sent to the port's subscribers at
once (`snd_seq_event_output_direct`).

## Sources and checks

- **Where the facts come from:** the ALSA library's documentation and
  headers (the sequencer and its MIDI event encoder); Apple's CoreMIDI
  reference (`MIDIClientCreate`, `MIDIOutputPortCreate`,
  `MIDIPacketListAdd`, `MIDISend`); Microsoft's documentation of
  `midiOutOpen`, `midiOutShortMsg`, `midiOutLongMsg` and
  `midiOutGetDevCaps`; the channel mode messages (120, 121, 123) and
  message lengths from the MIDI 1.0 specification.
- **Confidence:** from the code. The back ends were built, not played:
  ALSA's here, where it loaded and found no sequencer (no `/dev/snd/seq`);
  WinMM's by a MinGW cross compiler; CoreMIDI's is left to the macOS CI
  build. None has sent to a device.
- `tests/common/midi_port.cpp` (`common.unit.midi_port`):
  - messages sent at their times on the clock and none before, with
    silence heard, and at the next read without a clock;
  - a reset's and the end's 48 channel messages;
  - message lengths;
  - the choice: an output that isn't there gives the engine's own
    instruments and an error; the first output, where this machine has
    one and it opens (Windows' CI machine lists its GS synthesizer);
  - the launcher's rows, the output's needed only by its choice.
- `tests/common/midi_out.cpp` (`common.unit.midi_out`, *port*): a
  program's midiOutShortMsg, running status and midiOutLongMsg through
  WINMM reach a port in order, and nothing's heard.
- Not checked: a real synthesizer or device on any system.

## Used by

- `src/audio/midi.cpp` (`GeneralMidiSynth`) and
  `src/audio/midi_choice.cpp`, so every engine with MIDI music
  (`GameplayCapabilities::midiSynth`: SimAnt, the windows engine, the DOS
  machine);
- `src/gui/launcher_settings.cpp`: the rows.
