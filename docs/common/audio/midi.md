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

Left out: format 2, system exclusive messages, texts and lyrics, key and
channel pressure, and the Roland GS and Yamaha XG extensions but for banks.

A player's own instruments are a setting an engine can offer
([soundfont.md](soundfont.md)).

## How it works

Every track's messages become one list, in order of time and then of
track, each with its seconds worked out from the tempos. `MidiPlayer`
renders up to the next message, sends it, and goes on, so notes start on
their own frame whatever size the mixer asks for.

A seek, and so a loop, lets every note go, sets each channel as it is at
the start (its instrument, volume and place too, which a reset of the
controllers leaves), and sends again everything but notes up to the new
place. A tune that ends in a fade isn't silent the second time, and what still
rings of it is cut short, or it would come back at full volume: on each channel
whose volume and expression make it less than half as loud as in the tenth of a
second after the new place. Any other rings on, as loud and on the side that the
tune sets in that time, not as the synthesizer starts until it does.

**Music twice.** Windows 3.1's MIDI Mapper was made for files that hold the
music for "extended" synthesizers on channels 1 to 10 and once more, for
"base-level" ones with few voices, on 13 to 16, the drums on 10 and 16. A
file with notes in both ranges and none on 11 and 12 is taken for one
*(inferred)*, by the engines whose games have such files: any other tune may
use the same channels. Played whole it would double every part. The base part's
drums are moved to channel 10.

## Sources and checks

- **Confidence:** published: the MIDI Association's Standard MIDI Files
  and MIDI 1.0 specifications, and Microsoft's
  [authoring guidelines](https://learn.microsoft.com/en-us/previous-versions/ms706219(v=vs.85))
  for the two parts.
- **Checked** by `common.unit.midi`: the messages sent and their times, a loop
  of a tune that ends quiet or fades out, one of a steady volume, one whose
  first notes are many, and each synthesizer's pitch and level. No game's file
  has been tried.

## Used by

- **`simant`**: SimAnt's music, through
  [MMSYSTEM](../x86/win16-multimedia.md).
- **`tilepuzzle`**: a game's [tunes](../../engines/tilepuzzle/formats/sounds.md#tunes).
