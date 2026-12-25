# The PC's speaker

## What it is

The one sound every PC had before sound cards: a square wave from its
timer, one note at a time. `audio::PCSpeaker` (`src/audio/pc_speaker.cpp`)
plays a list of notes to [the mixer](mixer.md).

## What Reluva supports

- Notes as games keep them: the count they'd give the timer, and a length.
  0 is silence.
- A tune played once or over and over; another one takes its place at once.

Speech and sampled sound, made by switching the speaker very fast, aren't
done. Nor is how the small speaker itself coloured the sound.

## How it works

- **The timer** counts at 1,193,182 a second. Its channel 2 drives the
  speaker, in mode 3: given a count of N, it's high for half of N, low for
  the other half, and again. If N is odd, the high half is one longer.
- **A new note** given to the timer while it's sounding starts when the
  half that's playing is over. After silence, a wave starts afresh, high.
  Setting the mode again before each note starts a new wave too. Reluva
  doesn't do that one: at most half a wave's difference.
- **Lengths** are counted by the same clock. A game times its notes with
  the timer's interrupt, so a tick is a whole number of counts, and a tune
  keeps time however the sound is cut into pieces.
- **A sample** is the average of the wave over the sample's own time, worked
  out in whole numbers: a note is in tune although its edges fall between
  samples, and it's the same on every computer. Notes too high to hear come
  out nearly silent, as they should.
- **How loud:** a quarter of the most there is. It's Reluva's choice, as
  square waves sound louder than others of the same height; the player's
  volumes change it.

## Sources and checks

- **Where the facts come from:** Intel's
  [82C54 datasheet](https://pdos.csail.mit.edu/6.1810/2004/readings/hardware/82C54.pdf)
  (order number 231244-006, October 1994), mode 3. The timer's clock, and
  that channel 2 is the speaker's, are from
  [a page on the PC's timer](https://ic.unicamp.br/~celio/mc404s2-03/8253timer.html);
  both read December 2026. It rounds the clock to 1,193,180: that's the PC's
  14.31818 MHz crystal divided by 12, so 1,193,182 *(inferred)*.
- **How it was checked:** `common.unit.dos` compares the wave count by
  count with what the datasheet says, and a note's pitch, length and edges
  at a sound card's rate. It hasn't been compared with a real PC's.
- **Confidence:** published unless marked.

## Used by

- The testbed: D for its DOS screen, then Space (`reluva-viewer testbed`).
- Wheel of Fortune, so far in its data viewer
  ([sound.md](../../engines/wof/systems/sound.md)).
