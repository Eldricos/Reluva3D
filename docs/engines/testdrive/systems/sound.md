# Test Drive: sound

> **Status:** done · **Code:** `src/engines/testdrive/game/sound.cpp`, `game/tune_player.cpp`, `src/audio/pc_speaker.cpp` · **Checked against:** the original's own code, run in an emulator · **Confidence:** confirmed unless marked

## Overview

The PC's own speaker, and no sound card: a tune on four of the screens, and
while driving the engine, the tyres and the radar detector, one note at a
time. A crash, the police and the dealership are silent.

## How it works

The speaker is given a square wave by the timer chip's second counter
(ports `0x42` and `0x61`), whose divisor sets the note
([pc-speaker.md](../../../common/audio/pc-speaker.md)). All of it is done
by the timer's interrupt (`0x6a1f`), 100 times a second, and while driving
before [the driving's own part](driving.md#the-clock) of the tick.

### Tunes

What's played is a string of notes and commands, as in
[TDSND.SND](../formats/tdsnd-snd.md). There can be two at once
(`DS:0x643e`):

- **one tune** (`0x8a3e`), played to its end;
- **one behind it** (`0x8a0e`), which comes round again and again, from its
  start each time the other is over.

A note that has begun is played to its end. A new tune starts after it, and
one that's stopped (`0x89f0`, or `0x8a08` for both) goes on until then. Only
the timer's being set anew, before and after a drive, cuts it short
(`0x69cf`).

| Where | Tune | From, to |
|---|---|---|
| The intro | `sng2` | `0x391`, `0x3de` |
| Choosing a car | `sng4` | `0x9a8`, `0xa3f` |
| Typing a name for the score table | `sng3` | `0x149a`, `0x1626` |
| The gas station | `sng1` | `0x19a7`, `0x1b2f` |

### Driving

A drive's sound is a tune too, of two notes, in the program's own data
(`DS:0xb05`), and it's the one behind. The driving writes what the notes are
into the end of the notes' table, where nothing else is:

| Note | For | Ticks | The timer's divisor |
|---|---|---|---|
| 85 (`DS:0x64fc`) | The engine | 4 | By its revs |
| 86 (`DS:0x64fe`) | The tyres | 2 | `0x474` spinning, 1,047 Hz; `0x8e8` skidding, 523 Hz; `0xffff` neither |
| 87 (`DS:0x6500`) | The radar detector | 2 | 900, 1,326 Hz |

- **The engine and the tyres** are heard by turns, which has the engine
  chug. It's a wave for every 32 revs a minute, from 25 Hz at idle: the table
  at `DS:0x2077` has a divisor for every 64 revs. The revs it goes by
  follow the car's by up to 64 a tick (`0x3b43`), and a change counts from
  the engine's next turn.
- **The tyres quiet** is a wave of 18 Hz, too slow to be a note. Its half of
  27 ms runs on into the engine's turn, by the timer chip's own rules.
- **The detector** beeps each time it's drawn with a light on for a radar
  ahead (`0x35e2`; [dashboard.md](dashboard.md)): once a step for 8 steps in
  16, however near the radar is. It's the one tune (`DS:0xb0f`), so it cuts
  in after the note that's playing, and the engine starts anew after it.
- **After a wreck** the note that's playing is the last (`0x1ec0`), until the
  next car. So it is where the road ends (`0x1e80`).

The demonstration sounds the same.

### Turning it off

- **Ctrl-Q** turns the sound off after the note that's playing, and
  **Ctrl-S** on again (`0x68d8` and `0x68c5` on the screens, `0x5d40` and
  `0x5d2d` while driving). A drive's sound goes on from there; a tune is gone
  until the next one starts, unless both come within one note.
- **A pause** is silent (`DS:0x6424`). After it the note that was playing
  stays silent to its end.

## In Reluva

- `TunePlayer` plays a tune by the tick, as the interrupt does, and `Sound`
  has the game's: which screen has which, and a drive's. The engine's
  divisors are worked out, 1,193,180 ÷ (revs ÷ 32) rounded, which is what
  the table holds.
- `Display`, whose clock everything goes by, gives the speaker its note at
  each tick, and `audio::PcSpeaker` makes the wave of it. It plays by the
  launcher's *Master Volume*.
- *Small Speaker* in Game Settings, off to begin with, has it sound as
  through a speaker of a PC's size
  ([pc-speaker.md](../../../common/audio/pc-speaker.md#a-small-speaker)). The
  engine's low notes are then mostly clicks.
- `reluva-tool testdrive screens` prints the notes of a run, and `drive` a
  checksum of them; `play-run` has one for a whole game.
- On a screen that isn't waiting for a key, Ctrl-Q and Ctrl-S count when
  they're pressed; the original gets to them when it next looks at the
  keyboard.

## Sources and checks

- **Where the facts come from:** the program, at the addresses given, and
  Intel's data sheet for the timer chip.
- **How it was checked:** what the original's own code writes to the
  speaker's ports, against what `PcSpeaker` is given, at every tick
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-sound-compared)):
  115,994 notes on the screens and 333,031 steps of driving, no differences.
  The game's own output, written to a file as it ran, had the notes' pitches
  and lengths.
- How it sounds, on a real speaker or a recording of one, wasn't compared.
