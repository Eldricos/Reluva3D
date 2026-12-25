# MIDI music (`.mid`, `.rmi`)

## What it is

Standard MIDI Files: music as notes for a synthesizer. Read by
`src/audio/midi_file.cpp` (`readMidi`) and played by
`src/audio/midi_player.cpp`: `MidiSequencer` sends the messages in time,
to anything; `MidiPlayer` plays them through the mixer on one of two
synthesizers, [FM](fm.md) or [samples](soundfont.md).
`reluva-tool midi-render` writes a file's music as a WAV. What Windows 95's
programs play goes to [General MIDI instruments](general-midi.md) instead.

## What Reluva supports

- Formats 0 and 1, and either in a RIFF file (`.rmi`); time in beats, with
  its changes of tempo, or in film frames.
- Looping from any place, seeking, playing faster or slower, pausing, and
  the position in seconds or ticks.
- Windows 3.1's files with their music twice: `hasTwoParts` finds them, and
  `keepPart` keeps one part.
- On either synthesizer: program, bank, volume, expression, pan, modulation,
  the sustain pedal, pitch bend and its range, and the resets.

- System exclusive messages, for a game whose own driver takes them, and
  which track each message is from. The two synthesizers don't take them.

Left out: format 2, texts and lyrics, key and channel pressure, and the
Roland GS and Yamaha XG extensions but for banks.

There's no setting for a player's own instrument file yet: it comes with
the first game that plays MIDI.

## How it works

Every track's messages become one list, in order of time and then of
track, each with its seconds worked out from the tempos. `MidiPlayer`
renders up to the next message, sends it, and goes on, so notes start on
their own frame whatever size the mixer asks for.

A seek lets every note go, resets the controllers, and sends again
everything but notes from the start up to the new place.

**Music twice.** Windows 3.1's MIDI Mapper was made for files that hold the
music for "extended" synthesizers on channels 1 to 10 and once more, for
"base-level" ones with few voices, on 13 to 16, the drums on 10 and 16. A
file with notes in both ranges and none on 11 and 12 is taken for one
*(inferred)*. Played whole it would double every part. The base part's
drums are moved to channel 10.

## Sources and checks

- **Confidence:** published: the MIDI Association's Standard MIDI Files
  and MIDI 1.0 specifications, and Microsoft's
  [authoring guidelines](https://learn.microsoft.com/en-us/previous-versions/ms706219(v=vs.85))
  for the two parts.
- **Checked** by `common.unit.midi`: the messages sent and their times, and
  each synthesizer's pitch and level. No game's file has been tried.

## Used by

- **`carmen`**: `readMidi` alone, for the
  [tunes](../../engines/carmen/systems/sound.md) its own player plays.
- **`simant`**: SimAnt's music, through
  [MMSYSTEM](../x86/win16-multimedia.md).
