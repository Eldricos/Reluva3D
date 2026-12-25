# MIDI music (`.mid`, `.rmi`)

## What it is

Standard MIDI Files: music as notes for a synthesizer. Read by
`src/audio/midi_file.cpp` (`readMidi`, or `readMidiTracks` for the tracks as
the file has them) and played by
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
- Every message of every track, system exclusive ones and texts too, in
  files of any format, with `readMidiTracks`. Format 2's tracks are pieces
  of their own, so it's for the reader's caller to play them:
  [iMUSE](imuse.md) does.

Left out of what `MidiPlayer` plays: format 2, system exclusive messages,
texts and lyrics, key and channel pressure, and the Roland GS and Yamaha XG
extensions but for banks.

A player's own instrument file is a setting of each game that plays MIDI
(`settings::kMidiInstruments`), and `audio::loadInstruments` reads it.

## How it works

Every track's messages become one list, in order of time and then of
track, each with its seconds worked out from the tempos. `MidiPlayer`
renders up to the next message, sends it, and goes on, so notes start on
their own frame whatever size the mixer asks for.

`readMidiTracks` keeps a track that stops in the middle of a message, up to
that message, and marks it as cut short: the last tracks of two of Dark
Forces' files are.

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
  each synthesizer's pitch and level; and `readMidiTracks` on a file of
  format 2 made in the test, damaged and cut short. Dark Forces' 55 files are
  read with it.

## Used by

- **`simant`**: SimAnt's music, through
  [MMSYSTEM](../x86/win16-multimedia.md).
- **`jedi`**: Dark Forces' music
  ([gmd.md](../../engines/jedi/games/darkforces/formats/gmd.md)), with
  `readMidiTracks`.
