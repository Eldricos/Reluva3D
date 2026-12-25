# AdLib songs (`.mus`)

## What it is

Songs for the AdLib card in the format of the card's own maker, which DOS
games of 1987 to 1992 played with AdLib's driver built in: MIDI-like
events, and instruments in a bank of their own. Read and played by
`src/audio/adlib_song.cpp`. Other formats end in `.mus` too, id Software's
among them; these start with the bytes 1 and 0.

## What Reluva supports

- Version 1.0 songs, melodic (nine voices) or with percussion (six, and
  five drums), with changes of volume, tempo, instrument and pitch.
- What the song writes to the card's chip and when (`AdLibSequencer`), to
  the same whole numbers as AdLib's driver; and that played on
  [an emulated chip](fm.md) (`AdLibPlayer`), once, a number of times, or
  over and over.
- Instruments given as 28 words each. The files AdLib's own tools kept
  them in (`.SND`, `.BNK`) aren't read.

Controllers and channel pressure are passed over, as the driver does.

## The format

Numbers are little-endian. The header is 70 bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Version: major 1, minor 0 |
| 2 | 4 | The song's number |
| 6 | 30 | Name, ended by a 0 |
| 36 | 1 | Ticks in a beat |
| 37 | 1 | Beats in a measure |
| 38 | 4 | Length in ticks |
| 42 | 4 | Size of the events |
| 46 | 4 | How many events |
| 50 | 8 | Unused |
| 58 | 1 | 1 for percussion, 0 without |
| 59 | 1 | Semitones a full bend is, 1 to 12 |
| 60 | 2 | Beats a minute |
| 62 | 8 | Unused |

Then the events, each after its delay in ticks. A delay is one byte; each
`F8` before it adds 240. An event's first byte may be left out when it's
the last one's again.

| Event | Bytes after | What it does |
|---|---|---|
| `8n` | note, volume | lets channel n's note go |
| `9n` | note, volume | plays a note; with volume 0, lets it go |
| `An` | volume | changes the channel's volume |
| `Bn`, `Dn` | 2 and 1 | nothing |
| `Cn` | instrument | changes the instrument |
| `En` | low 7 bits, high 7 bits | bends: 0x2000 is none |
| `F0 7F 00` | whole, 128ths, `F7` | tempo: the song's own, times this |
| `F0` | up to `F7` | nothing |
| `FC` | | the end |

With percussion, channels 6 to 10 are the bass drum, snare drum, tom-tom,
cymbal and hi-hat.

An instrument has 13 values for each of its two operators, then a waveform
for each. A value is a word of which only the low byte counts: key scaling
of the level, frequency multiple, feedback, attack, sustain level, whether
it's sustained, decay, release, level, tremolo, vibrato, key scaling of the
envelope, and whether the first operator modulates the second.

## How it works

What the driver does with them:

- **Speed.** Ticks a second are beats a minute times ticks in a beat over
  60, whole, and at least 19. The timer's divisor for that is whole too.
- **Notes** sound an octave below MIDI's: note 60 is the chip's C of block
  4, 260 Hz.
- **Pitch.** 25 steps to a semitone, and a semitone is 6%, a little more
  than it should be; so B is only 93 cents below the C above it.
- **Volume** scales how far an operator is from silent. It's the second
  operator's alone, or a drum's own.
- **Drums.** The bass drum and the tom-tom have a pitch. The snare drum's is
  always seven semitones above the tom-tom's; the cymbal and hi-hat go by
  those two.
- **Holding a song** (`AdLibPlayer::setHeld`) lets go of its notes, which
  die away, and goes on later with what comes next. A note held through it
  isn't started again.
- **The end.** A looping song starts again a tick later, from its first
  event: the first delay isn't waited again.

## Sources and checks

- **Published:** the
  [songs](https://moddingwiki.shikadi.net/wiki/AdLib_MIDI_Format) and
  [instruments](https://moddingwiki.shikadi.net/wiki/AdLib_Timbre_Bank_Format),
  on the ModdingWiki.
- **From the code:** what the driver does, read in Avoid the Noid's copy of
  it (`0b33:0006` to `0c5c:0000` in its version 1.1).
- **Checked against the original:** its 13 songs were recorded as it played
  them in DOSBox 0.74-3, each to its end and on into its second time round.
  All 28,057 register writes recorded are Reluva's too, in the same order,
  and none more than 14 ms from its time after up to two minutes.
- **Checked** by `common.unit.adlib_song`, on songs made in code.
- **Confidence:** confirmed for what those songs use: notes, volumes,
  instruments and changes of tempo, on six voices of the chip's percussion
  mode. From the code for the drums, bends and songs without percussion,
  as none of them plays a drum or bends a note.

## Used by

- **`noid`**: Avoid the Noid's music
  ([sounds.md](../../engines/noid/formats/sounds.md)).
