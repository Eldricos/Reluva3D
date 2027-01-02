# MIDI music and its instruments

## What it is

MIDI messages and Standard MIDI Files (`.mid`, `.rmi`) played as sound.
`src/audio/midi.{h,cpp}` has the synthesizer that takes messages
(`GeneralMidiSynth`), the files (`readMidiFile`) and a file being played
(`MidiSong`). `src/audio/general_midi.{h,cpp}` has the instruments: General
MIDI's 128 programs and its drums, made by Reluva. Both use the DLS
synthesizer ([dls.md](dls.md)). Another reader and player, for engines'
own music and Windows 3.1's games, has a synthesizer in FM and takes
SoundFonts: [midi.md](midi.md).

## What Reluva supports

- **Messages:** notes, program and bank changes, pitch bend; the
  controllers for modulation (1), volume (7), pan (10), expression (11),
  the sustain pedal (64), All Sound Off (120), Reset All Controllers (121)
  and All Notes Off (123 and up). By registered parameter: the bend's range
  and fine and coarse tuning. Of the system exclusive ones, GM System On and
  Master Volume.
- **Not heard:** pressure, reverb and chorus sends, portamento, the
  sostenuto and soft pedals, and makers' own messages (Roland's GS,
  Yamaha's XG), so a file written for those plays as General MIDI.
- **Files:** formats 0, 1 and 2, timed by tempo or by SMPTE frames, alone or
  in a RIFF `RMID` file. One cut short plays up to the cut. One written
  twice over for Windows' MIDI Mapper is found by `hasTwoParts`, and
  `keepExtendedPart` leaves the part for extended synthesizers.
- **Voices:** 64 at once; a note beyond them cuts the oldest.
- **Instruments:** Reluva's own set, any DLS level 1 collection or
  SoundFont (`dlsInstruments`), such as the `gm.dls` that Windows has in
  `System32\drivers`, for the sound its players had, or an OPL3's FM
  voices (`fmVoices`, played by the [FM synthesizer](fm.md) in the
  synthesizer's place). Reluva has no copy of `gm.dls`; it looks for the
  player's own only on Windows, and only when they choose it.
- **The player's choice** (`audio/midi_choice.h`), offered in Game
  Settings for every game with MIDI music (`GameplayCapabilities::midiSynth`,
  the engine's own choice first): *MIDI Synthesizer* (`midi_synth`) is
  Reluva's General MIDI Set (`general`), OPL3 FM (`opl3`), an Instruments
  File (`file`, *Music Instruments*: `midi_instruments`), on Windows
  where it's there, Windows' gm.dls (`windows`), or, where the computer
  has one, a MIDI output of it ([`port`](midi-port.md), *MIDI Output*:
  `midi_port`). Every hosted API plays on
  the one choice: midiOut, MCI's sequencer in Windows 3.1 and in Win32,
  the DOS machine's MPU-401, and DirectMusic, which keeps Reluva's set
  for FM and for a port, as its synthesizer plays only DLS collections.
  A file that can't be read, or a port that won't open, plays the
  engine's own choice, and the game says why as it starts. An instruments file set before there was a choice gets `file`.

`reluva-tool midi-render <file.mid> <out.wav> [instruments.sf2|.dls]` writes
what a file sounds like; `fm` for the instruments plays it on the
[FM synthesizer](fm.md).

## How it works

### The instruments

No sound in the set is a recording, or was made from one. Each program is a
line of a table (`Recipe`): which partials it has, how fast they weaken
going up, how it starts and dies away, and how much noise, vibrato or
detuning it has. From it, eight waves are worked out, one an octave:

- **Partials** are those of the thing itself where physics gives them: every
  harmonic for a string or a cone, the odd ones for a closed pipe, the
  plucking point's pattern for a plucked string, 1 : 2.76 : 5.40 : 8.93 for a
  free bar, 1 : 4 : 10 for a tuned one, a bell's hum, tierce and quint.
- **All are whole cycles of the loop**, so it has no seam, and an inverse
  Fourier transform sums them at once. The start, where a struck note's
  higher partials die sooner or a horn's come later, blends the loop as it
  is at six moments.
- **Drums** are a falling tone, filtered noise and partials with no common
  pitch, in the amounts another table gives.

A program is made when it's first sent, on the sender's thread, in some tens
of milliseconds.

### Timing

The mixer asks for sound in blocks, so a message played as it arrived would
be up to a block out. Each is sent with its time, and played that far into
the block for that time, one block later. A song has a clock of its own that
moves with the sound.

## Sources and checks

- **Where the facts come from:** the MIDI Manufacturers Association's
  MIDI 1.0 specification (messages, controllers, registered parameters),
  its Standard MIDI Files 1.0, its Recommended Practice 15 (what Reset All
  Controllers leaves), and General MIDI System Level 1 (the programs, the
  drum keys from 35 to 81, the two exclusive messages). The bars' partials
  are in any textbook of acoustics.
- **The sound of each instrument is Reluva's own choice** *(inferred)*: what
  the table's numbers should be, nobody publishes. They've been measured, for
  pitch and loudness, more than listened to.
- **How it was checked:** `common.unit.general_midi`: every eighth program's keys
  and loops, notes' pitch with the bend and tuning, the controllers, a
  message heard at its time to the sample, files whole, cut short and wrong.
- **The choice:** `gui.unit.midi_choice`: each choice read as an engine
  reads it, a DLS file's instrument found, a file gone or not chosen
  giving the engine's own and the reason; the synthesizer on FM voices
  sounding a note and a drum, counting them, and GM System On cutting
  them; the launcher's rows; an old file setting moved. `dos.unit.fable`:
  the MPU-401's MIDI on the choice.
- **Not checked:** a real `gm.dls`, or a game's own music on FM through
  the synthesizer (SimAnt's, which played on FM before by another route).
- **Confidence:** published for the messages and files.

## Used by

- **WINMM's MIDI output** in the emulator ([midi-out.md](../x86/midi-out.md)).
- **MCI's sequencer**, in Win32 and in Windows 3.1 (SimAnt's music, on
  OPL3 FM unless the player chooses otherwise).
- **The DOS machine's MPU-401** ([mpu401.md](../pc/mpu401.md)), its
  UART's MIDI played in the machine's time.
- **The MT-32 map** ([mt32-map.md](mt32-map.md)): MT-32 music's
  timbres on these instruments.
