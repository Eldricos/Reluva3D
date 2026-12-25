# The PC speaker

## What it is

Sound as a PC's own speaker made it: a square wave, on or off, whose pitch
a program sets by a number the PC's timer divides its clock by.
`speakerSound` in `src/audio/pc_speaker.cpp` turns a list of those numbers
into a sound.

## What Reluva supports

- One note after another, all as long as each other, silences among them.
- Both ways programs keep a note going: telling the timer its number again
  at each step, which starts the wave over, or only when it changes.

Speech and samples played by switching the speaker very fast aren't
supported. Nor is what the speaker itself did to the sound: a small cone in
a metal box, different in every machine.

## How it works

The timer's clock is 1,193,182 Hz. A note's number divides it: 1,000 is
1,193 Hz. The wave is high for the first half of each turn and low for the
second (the timer's mode 3). A step's length is given in the same clocks,
since a program times its steps by dividing the same clock for its
interrupt.

Each sample is how much of its time the wave was high, less how much it was
low, so that notes too high for the sample rate fade out rather than turn
into lower ones. A silence is a level of nothing, not the wave's low side:
the speaker doesn't click at each note's end, as the real one could
*(guessed)*.

## Sources and checks

- **Confidence:** published for the timer, in Intel's 8254 data sheet, and
  confirmed for steps and pitches, against DOSBox 0.74's sound from five
  Commander Keen games ([how](../../engines/keen/formats/vorticons-sounds.md#sources-and-checks)).
- **Checked** by `common.unit.pc_speaker`: pitch, length, silence, waves
  that start over, and notes too high to hear.
- **Not checked** against a real machine. DOSBox doesn't start the wave
  over when a program writes the number again, though the timer's data sheet
  says that writing the mode does.

## Used by

- [Commander Keen](../../engines/keen/README.md): every sound of episodes 1
  to 3, and those of 4 and 5 for a machine without an AdLib.
