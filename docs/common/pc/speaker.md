# The PC speaker

## What it is

The PC's speaker as sound, in `src/emulation/pc/speaker.cpp`
(`pc::Speaker`): the timer's counter 2 and port 61h's bits drive it, as
on an AT, and the machine mixes it with the sound card's. It's part of
item D23 of the [expansion plan](../../expansion-plan.md#d-dos-games),
for [the real-mode machine](../dos/real-machine.md).

## What Reluva supports

- **Tones** *(published)*: counter 2 in mode 3, its gate port 61h's bit
  0, its output reaching the speaker when bit 1 is set. A program's
  count gives its pitch, 1193182 Hz over the count.
- **A wave made by hand** *(published)*: with the gate off, counter 2's
  output stays high, and a program writing port 61h's bit 1 itself
  moves the speaker as it writes, as games' sampled sound on the
  speaker does.
- **Other modes**: counter 2's output in any of the 8254's modes, as
  [the timer](devices.md#the-timer-and-port-61h) works it out.
- **Its sound**: 44100 frames a second, mono, a quarter of full scale
  at its loudest *(guessed)*, and a level held for long falls to
  silence, as a speaker's cone comes back *(guessed)*.

## What it leaves out

- **The cone itself**: no model of the paper and the coil, nor of a
  real speaker's few kilohertz. A frame is the plain average of its
  time, so a tone above 22 kHz comes out as its level, with a ripple of
  a few hundredths of full scale where a frame's end cuts a period
  short.
- **The Tandy's and PCjr's sound chip**: on [its own page](sn76489.md).

## How it works

The timer works out counter 2's output for any of its clocks from its
count and mode, without counting down (`Pit::speakerHigh`). The speaker
asks it, for each frame, how many of the frame's master clock cycles
the input was high: each whole timer clock is 12 cycles, and the clocks
at a frame's two ends count for the part of them inside it. Before a
write that may change the input (port 61h, counter 2's count or its
control word), the timer calls the speaker (`beforeSpeaker`) to make its
frames up to then, so each frame is worked out with what was true in
it.

The level then goes through a filter that takes out what's held,
y = x − x′ + 0.995 y′, rounded towards 0 so that silence is 0.

## Sources and checks

- **Counter 2, its gate and port 61h**: Intel's 8254 datasheet and
  IBM's *AT Technical Reference*, as for [the timer](devices.md).
- **Confidence:** published for the timer and port 61h, and checked
  with programs, guessed for the loudness and the filter.

`common.unit.speaker` checks, on the timer alone:

- **A tone**: 440 Hz, as a program sets it, for a second: 440 rises
  through 0 and as many frames as the rate; then silent once off.
- **Silence**: the gate on and bit 1 off, or neither.
- **A wave by hand**: port 61h's bit 1 written 200 times a second, the
  gate off: 100 rises.
- **Above the rate**: 298 kHz, under a sixteenth of a heard tone.

`common.unit.real_machine` checks a program's 440 Hz for nine of the
timer's ticks on the machine.

## Used by

[The real-mode machine](../dos/real-machine.md).
