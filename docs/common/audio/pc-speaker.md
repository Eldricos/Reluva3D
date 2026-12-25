# The PC's speaker

## What it is

The one voice every PC has: a timer that switches the speaker back and
forth. `PcSpeaker` in `src/audio/pc_speaker.{h,cpp}`.

## What Reluva supports

- A square wave of any length the timer can count, started and stopped.
- **Not supported:** playing samples through it, by switching it faster than
  can be heard.

## How it works

The timer (an Intel 8253's third counter, in its mode 3) runs at
1.193182 MHz, and gives a wave as long as the number a program sets it to:
0 stands for 65,536, and 1 isn't allowed, which Reluva plays as silence.
The first half is the longer by a tick when the number is odd.

A program sets the mode before each number, which starts the wave from its
beginning, and so does `play`. Without that, the timer would first finish
the half wave it's on. That isn't imitated.

There's one loudness, on or off. How loud isn't written down anywhere:
Reluva's wave is half as high as the loudest of the
[SN76496](sn76496.md)'s, so that music for either is about as loud. Each
sample is the mean of the wave over the sample's time.

A real speaker is small, and gives high sounds better than low ones. That
isn't imitated.

## Sources and checks

- **Where the facts come from:** Intel's data sheet for the 8254 (order
  number 231164-005, 1993), pages 12, 13 and 17. That is the 8253's
  successor, and by the data sheet does all that it does; the 8253's own
  wasn't found. The clock is a twelfth of the computer's crystal,
  14.31818 MHz, in IBM's *PCjr Technical Reference* (1983), whose listing of
  the BIOS rounds it to 1,193,180 Hz.
- **How it was checked:** `common.unit.sound_chips`: its pitch, its longest
  wave, off and on.
- **Confidence:** published.

## Used by

- **`agi`**: the sounds of Sierra's games, as on a PC
  ([sound.md](../../engines/agi/games/mumg/systems/sound.md)).
