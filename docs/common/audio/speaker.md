# PC-speaker sounds

## What it is

Sounds as a PC's speaker played them, for an engine that makes its own:
`src/audio/speaker.{h,cpp}`. The speaker is one square wave from the
PC's timer chip, on or off; a program of the DOS years set its pitch
afresh at each tick of a clock of its own, stepping and sweeping it, and
the speaker could play one sound at a time. Here a sound is written as
steps, rendered into a `Sound` for the [mixer](mixer.md), and played on
one voice that a sound of higher priority holds.

## What Reluva supports

- **Steps** (`SpeakerStep`): a tone held, a sweep from one pitch to
  another, or the speaker off, each for a number of ticks, 1 to 1000;
  4000 ticks in all. The tones are 19 to 20,000 Hz: the timer's largest
  divisor, 65535, gives 18.2 Hz.
- **As text** (`parseSpeakerSteps`, `formatSpeakerSteps`): the steps
  between spaces, `<hz>x<ticks>`, `<from>-<to>x<ticks>` and `0x<ticks>`:
  `200-800x9 0x2 90x2`. What's wrong is said, naming the step.
- **Rendering** (`renderSpeaker`): mono 16-bit samples at any rate, with
  the ticks a second (140 unless given), the wave's height, and a
  low-pass's cutoff, or none.
- **One voice** (`SpeakerVoice`): a sound played through the mixer cuts
  the one sounding, unless that one's priority is higher; then it isn't
  played.

No volume but on and off, no second voice, no noise: the speaker had
none. Nor is the speaker as a program drove it itself, port by port: an
emulated PC's speaker is its own work.

## How it works

**Ticks.** Tick n of a sound starts at frame n × rate / tick rate,
rounded down, so a sound is as many frames long as its ticks come to at
any rate, and none drifts: at 44,100 Hz a tick of 140 a second is 315
frames; at 48,000 Hz, 342 or 343. A sweep's tone at each of its ticks is
`from + (to - from) × k / (ticks - 1)`, whole hertz rounded toward
`from`, so its last tick is `to` (`speakerTones` gives them).

**The tone** is the timer's nearest: its clock, 1,193,182 Hz, over the
whole divisor nearest it, 1 to 65535. The wave's place in its period is
counted in whole clocks times the rate, a frame moving it on by the
clock, so the pitch is exact however the rate divides it. It's high for
the first half of its period, low for the second, the height given each
side of 0. When the tone changes, the wave keeps its share of the period,
exactly, in whole numbers: its place times the new divisor over the old,
so a sweep doesn't click at each tick; while the speaker is off it
plays 0 and the wave holds where it was, starting again from there.

**The low-pass** is one pole: each frame the output moves a share of the
way to the wave, the share `1 - e^(-2π × cutoff / rate)` in 65536ths,
worked out once with `maths::exp` and the rest in whole numbers, so a
sound is the same on every system. It softens the wave's edges, and with
them some of what a square wave aliases into above half the rate; it
doesn't remove it. It never passes the wave's height. A cutoff of half
the rate or more is none.

**The voice** keeps the handle and priority of the sound it last played;
a sound still playing in the mixer (until the mixer's next `mix()` after
its end) is sounding.

## Sources and checks

- **Confidence:** published for the timer's clock and its divisor's
  range, from the PC's technical references; Reluva's own for the ticks,
  the low-pass and the voice's priorities, a likeness of how the speaker
  was used rather than a copy of any program's.
- **Checked** by `common.unit.speaker`: the steps as text and back,
  every kind of bad step named; each tick's tone, a sweep by whole hertz
  ending at its `to`; frames by ticks at rates that don't divide (342 and
  2,400 at 48,000 Hz, 315 a tick at 44,100 Hz); 1,000 Hz as the clock
  over 1193, seven frames high at 14,000 Hz then low, 102 of 200 frames
  high and none but the two heights, the speaker off as 0 and the wave on
  again where it was; the same twice over; the low-pass's first frame
  short of the height and rising, never past it, settled a half-period
  on; and the voice, a lesser sound not cutting a greater, an equal or a
  greater one cutting, anything once it's done, nothing for an empty
  sound or without a mixer.

## Used by

- **`platformer`**: Options' PC Speaker sound effects, the engine's own
  set and a game's `speaker.txt`
  ([sound.md](../../engines/platformer/systems/sound.md#the-pc-speaker)).
