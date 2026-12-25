# Wheel of Fortune: sound and time

> **Status:** done · **Checked against:** what the running original told its speaker, and when, and the code · **Confidence:** from the code unless marked

## Overview

Two tunes and three effects on the PC's speaker, one note at a time. The
timer that plays them also counts the game's time.

## How it works

### The timer

The program sets the PC's timer to a divisor of 18,643 (`0x4b44`)
*(confirmed)*: 1,193,182 / 18,643, or 64 ticks a second. On each (`0x4cbb`)
it adds one to a count, which every wait in the game is measured by, and
goes on with the tune.

It's stopped while files are read as a round starts, and while the players
are asked for: nothing plays then, and a tune that was playing doesn't come
back. The title's ends this way. As it stops, the program works out the time
that passed and sets DOS's clock right.

### A tune

Pairs of 16-bit numbers, in the program's data:

1. **The pitch,** as a divisor of 1,193,182 Hz for the speaker's square
   wave; 0 is silence.
2. **The length** in ticks. 0 ends the tune, and `0xffff` starts it again.

Only one plays at a time: starting another ends the first (`0x4c63`), and
its first note comes with the next tick. The speaker's mode is set once, as
a tune starts. After that the timer is only given each note's divisor
(`0x4d0b`), so a note begins once the wave's half before it is over.

| Offset | Notes | Ticks | Repeats | What |
|---|---|---|---|---|
| `0x0d7e` | 1 | 2 | No | A tick: each step of the wheel, each second of the clock |
| `0x0d86` | 2 | 7 | No | A ding: a letter found |
| `0x0d92` | 3 | 34 | No | A turn lost |
| `0x0da2` | 45 | 542 | Yes | Solved |
| `0x0e5a` | 77 | 588 | Yes | A third tune. Nothing in the program plays it |
| `0x0f92` | 122 | 1,610 | Yes | The title |

## In Reluva

All of them are played where the game does, with
[pc-speaker.md](../../../common/audio/pc-speaker.md)'s code, through the
mixer: `src/engines/wof/output.cpp`. The data viewer's Tunes page plays each
by itself, and `reluva-tool wof tune` saves one as a WAVE file.

The timer's stops need nothing in Reluva but the end of the tune.

## Sources and checks

- **Where the facts come from:** the program's code and data, at the
  addresses given.
- **How it was checked:** what a whole game in the original told the timer
  and the speaker was logged by `tools/wof-re/pc.py`.
- **What came out of the speaker** was measured in DOSBox, over four games:
  each note's pitch and length were those logged
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-stand-in-against-dosbox)).
  No person has listened to them beside the original's.
- **When each is played** was compared with Reluva's over whole games
  ([playing.md](playing.md#sources-and-checks)) *(confirmed)*.
