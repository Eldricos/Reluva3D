# The PC's speaker

## What it is

`src/audio/pc_speaker.{h,cpp}` (`reluva::audio::PcSpeaker`) is the speaker
inside a PC, for DOS games that play their sound on it: one square wave at
a time, or silence. It's an `OutputStream` of [the mixer](mixer.md)'s.

## What Reluva supports

- A game says what the speaker is given at each step of its own timer:
  whether it's on, and the timer chip's divisor (`SpeakerTone`). The steps
  are heard one after another, each for its whole length.
- It isn't there yet for games that move the speaker themselves, bit by
  bit, for speech or drums. Those need the moments within a step.

## How it works

**The wave.** A PC's timer chip counts down a clock of 1,193,182 Hz from a
divisor, and its output is high for half of the count and low for the rest.
A program writes the divisor to port `0x42`, a byte at a time, and turns the
speaker on by the low two bits of port `0x61`. The chip's own rules can be
heard, so they're kept:

- Turned on, the wave begins anew, and high.
- A new divisor written while it's on counts only from the end of the half
  that's under way. After a very low note the next therefore starts late,
  by up to 27 ms.
- Of an odd divisor, the high half is one longer; 0 stands for 65,536.

**The samples** are each the wave's average over the time they stand for,
which keeps out most of the false notes that a square wave taken at single
moments would have.

**The time.** The game's steps come from its own thread, never quite
evenly. While the next is late, the note goes on, as a real speaker's would,
and whatever comes late is heard late from there on, which leaves room for
the next delay. So nothing has to be set, and the sound is only as late as
the computer makes it. Two limits: steps that wait for longer than the
output asks for at once and 50 ms more are dropped, the oldest first; and
after a quarter of a second without a step it's silent.

### A small speaker

A PC's own was 2¼ inches wide, and sounded thinner than its wave. If a game
asks for it, the wave goes through two filters of the second order: one takes
out what's below 450 Hz, where such a speaker resonates and below which it
hardly moves the air, and one what's above 5,000 Hz. A low note is then
mostly the clicks of its edges.

*Inferred:* no measurement of a PC's own was found, and they differed from
one to the next. The numbers are a maker's for a speaker of 4 cm (the
S150SL-PC in
[Intervox's data sheet](https://media.onlinecomponents.com/productfiles/mf-icc/sr900r-pc.pdf)):
a resonance of 450 Hz, and sound up to 5,000 Hz. [Another
one](https://adafruit.com/products/1891) as large resonates at 440 Hz. A
PC's, being larger, would go somewhat lower. The case, which changes the
sound too, isn't there.

## Sources and checks

- **Where the facts come from:** Intel's data sheet for the 82C54 timer
  chip, its mode 3, which the PC sets the speaker's counter to; the ports
  are the PC's, as every program that uses the speaker shows.
- **How it was checked:** `common.unit.pc_speaker`: notes by their length
  and number at several rates, the change from one to the next, and steps
  that come late or all at once; and through a small speaker, how strong low,
  middle and high ones are. It wasn't compared with a recording of a real
  speaker.
- **Confidence:** published, but for the small speaker's sound.

## Used by

- **`testdrive`**: all of its sound
  ([sound.md](../../engines/testdrive/systems/sound.md)).
