# Test Drive: sound

> **Status:** not started · **Code:** none yet · **Checked against:** the code only · **Confidence:** from the code unless marked

## Overview

The PC's own speaker, and no sound card: tunes, and while driving the
engine and the road's other noises, one sound at a time.

## How it works

The speaker is given a square wave by the timer chip's second counter
(ports `0x42` and `0x61`), whose divisor sets the note. Everything is
timed by the 100 ticks a second of
[the driving's clock](driving.md#the-clock).

- **Tunes** are played by the timer's interrupt (`0x6a1f`), from
  [TDSND.SND](../formats/tdsnd-snd.md). One can wait behind another.
- **The engine's note** follows the revs: they move by up to 64 a tick
  towards the car's, and every 64 of them have a divisor in the table at
  `DS:0x2077` (`0x3b43`).
- **The tyres:** the driving says at each step whether they're quiet,
  spinning or skidding, as one of three numbers at `DS:0x64fe`: -1,
  `0x474` and `0x8e8`.
- **Ctrl-Q** stops the sound, and **Ctrl-S** starts it again.

## In Reluva

Not done yet. The driving has what the sound is to follow: the revs the
engine is heard at, and what the tyres do.

## Sources and checks

- **Where the facts come from:** the program.
- **How it was checked:** not yet against the original's sound.

## Open questions

- How the engine shares the speaker with skids, crashes and the police.
