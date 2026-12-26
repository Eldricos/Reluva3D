# The PC speaker, and BASIC's `SOUND` and `PLAY`

## What it is

The loudspeaker every PC had, which DOS games without a sound card played
on: a square wave, or nothing. Many were written in Microsoft BASIC, whose
`SOUND` plays a note and whose `PLAY` a tune written as a string. Notes
become samples in `src/audio/pc_speaker.cpp` (`renderSpeaker`), and BASIC's
statements become notes in `src/audio/basic_sound.cpp` (`BasicSound`).

## What Reluva supports

- Notes and silences one after another, to the timer chip's clock.
- `SOUND`, and all of `PLAY` but `X` and `=`, which name a program's
  variables: a game in C++ writes those out itself.
- Neither sampled sound on the speaker (made by switching it very fast) nor
  a program that drives the timer chip itself.

Each sample is the wave's mean over its time, which keeps high notes from
whistling. A note starts its wave anew, where the chip finishes the half
wave it is in first; it can't be heard.

## How it works

The timer chip counts at 1,193,182 Hz. The speaker's channel divides that
by a number, 1 to 65,536, for the pitch.

**`SOUND` frequency, duration** plays the frequency in Hz, for a duration in
ticks of the PC's clock, 18.2 a second. A frequency of 0 is silence; 1 to 36
are an error. Compiled BASIC plays it like this:

1. The duration times 22, rounded, is its length in *units*. With none, a
   duration under about 0.023, it plays nothing. A duration of 0 stops what
   is playing.
2. The divisor is 1,193,180 over the frequency, rounded down. Silence is a
   divisor of 18, 66,000 Hz.
3. While it plays, the timer interrupts every 2,048 clocks, 582.6 times a
   second, and a note lasts its units and half as many again, rounded down.

So one tick of `SOUND` is 33 interrupts, 56.6 ms, a little longer than the
clock's own 54.9, and the shortest note is one interrupt, 1.7 ms.

**`PLAY` tune** goes through a string; blanks don't count, nor small or
capital letters, and a number may end with `;`. What it sets stays for the
next `PLAY`:

| Command | What it does | At first |
|---|---|---|
| `A` to `G` | a note, with `#` or `+` for sharp and `-` for flat, then its length if not `L`'s | |
| `N`n | note n of 84, from octave 0's C; 0 is a rest | |
| `P`n | a rest of that length; none for 0 | |
| `.` | after a note or rest: half as long again, a quarter for the next... | |
| `L`n | the length of notes after it, 1 (whole) to 64 | 4 |
| `T`n | the tempo, 32 to 255 quarter notes a minute | 120 |
| `O`n, `<`, `>` | the octave, 0 to 6; one down; one up | 4 |
| `MN`, `ML`, `MS` | notes sound for 7/8, all, or 3/4 of their length | `MN` |
| `MF`, `MB` | the program waits for the tune, or goes on while it plays | `MF` |

A note's length in units is 96,000 / (tempo x length), rounded down. The
silence at its end is a note of its own: an eighth or a quarter of the
units, and what sounds is the rest of them, each rounded down.

The pitches are the top octave's, 4186, 4435, 4699, 4978, 5274, 5588, 5920,
6272, 6645, 7040, 7459 and 7902 Hz from C, halved for each octave down and
rounded, so octave 2's A is 440 Hz. E and B have no sharp, C and F no flat.

With `MB`, up to 38 notes wait to be played, silences too; a `PLAY` or
`SOUND` that needs room waits for it. With `MF`, a `SOUND` waits for the
one before to end. A `PLAY` looks at which it is only once all its notes
are waiting (`1068:4dcc`), so a tune that starts with `MF` and ends with `MB`
doesn't hold the program. A program starts with `MF`, and what a tune sets
stays.

### Starting from silence

For a note after silence, BASIC first sets the channel's mode (the byte B6 to
port 43h) and leaves its count for the next interrupt, up to 55 ms later, as the
clock still runs at its usual pace. By Intel's data sheet of the 8254 a channel
whose mode was set stops, and its output rests, until it gets a count: silence.
DOSBox 0.74 goes on with the count from before, so the last note's pitch comes
first; a small program that does only this showed it. Reluva is silent there, or
rather starts the note at once. No real PC was tried *(inferred)*.

## Sources and checks

- **Where the facts come from:** the runtime library inside `paganitzu`'s
  programs (Microsoft's compiled BASIC, QuickBASIC 4 or its Professional
  Development System), by reading what its `SOUND` and `PLAY` do, at
  `1068:9760` and `1068:4a5c` in `paga1.002`. What the statements are and
  their ranges is also in Microsoft's published manuals.
- **How it was checked:** `common.unit.pc_speaker`; and the sounds of
  `paganitzu`'s three games, recorded in DOSBox, whose pitches and lengths are
  the same.
- **Confidence:** confirmed, but for [the start of a
  note](#starting-from-silence).

Interpreted BASIC (GW-BASIC, QBasic) takes the same strings; whether it
times them the same hasn't been checked.

## Used by

- **`paganitzu`**: every sound it has.
