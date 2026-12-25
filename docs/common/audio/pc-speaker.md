# The PC speaker

## What it is

The PC's own speaker as DOS programs used it, for a PC without a sound
card: `src/audio/pc_speaker.cpp`. All a program can do is push it out or
let it back, or have the timer chip do so for a tone.

## What Reluva supports

- **Tunes** (`SpeakerTune`): notes as the timer's divisor and how many of
  the clock's ticks they last, once, a number of times or over and over.
- **A program at work** (`PcSpeaker`): the two bits of port 0x61 and the
  timer's divisor, set as the program would, and the sound made for as much
  time as has passed.
- **Sampled sounds** (`speakerSample`): one bit a sample, as programs send
  them to the speaker directly.

## How it works

- **Pitch and time.** The timer chip counts 1,193,182 times a second. A
  note is that over its divisor; a tick is 65,536 counts, 18.2 a second,
  unless the program has changed it. Half of each period is out, half back.
- **The two bits.** Bit 0 lets the timer count, and bit 1 lets what it puts
  out reach the speaker. With only bit 1 the timer's output stands high, so
  the speaker is pushed out and stays.
- **Averages.** Each sample is how much of its time the speaker was out, not
  where it was at one moment. A square wave has harmonics far above what
  any rate can hold, which would come back as false tones.
- **The cone** settles back from a level that stays, below 20 Hz, so
  silence is silent whichever way the speaker was left.

What isn't modelled is a real speaker's small size: it has next to no bass,
and rings at some pitches.

## Sources and checks

- **Confidence:** published, in Intel's data sheet of the 8253 timer chip
  and IBM's technical reference for the PC. The cone is guessed.
- **Checked** by `common.unit.pc_speaker`: pitches, lengths, silence, loops,
  the port's bits, and the order of a sample's. Avoid the Noid's 13 tunes
  were recorded from DOSBox 0.74-3, and each of the 4,538 notes heard was at
  the pitch and time worked out for it here.

## Used by

- **`noid`**: Avoid the Noid's tunes, effects and laughs
  ([sounds.md](../../engines/noid/formats/sounds.md)).
