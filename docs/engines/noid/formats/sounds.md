# Avoid the Noid: music and sounds (`MDIDF.BIN`, `SOUNDS.SND`, `LAUGH2`)

> **Status:** decoded · **Code:** `src/engines/noid/formats/speaker_sounds.cpp`, `src/audio/adlib_song.cpp`, `src/audio/pc_speaker.cpp` · **Checked on:** version 1.1, all 13 songs, 13 tunes and 14 sounds · **Confidence:** confirmed unless marked

## Overview

With an AdLib card the game plays a song on it, else a simpler tune on the
PC's speaker. The effects and the Noid's laughs are always the speaker's.

## Layout

### The songs

`MDIDF.BIN` is a bank of 14 [packed](packed.md#the-musics-bank) parts. The
first is 21 instruments, the others 13 [AdLib songs](../../../common/audio/adlib-song.md).

### The speaker's tunes

In the [program](program.md): a pointer to each of 13, which is a list of
notes. A note is the timer's divisor (a word; 0 for silence) and how many of
the PC's 18.2 ticks a second it lasts (a word). A note of 0 ticks ends the
tune.

### The effects and laughs

`SOUNDS.SND` has 6 sounds and `LAUGH2` has 8, one after another to the end
of the file (`0a04:000e`): the size in bytes (a word), then the sound, one
bit a sample, the highest bit of each byte first.

## Behaviour

- **Which is heard:** screen n has song or tune n of 0 to 12 (`095b:0031`).
  The title has the street's, the last scene the 13th *(from the code)*.
- **A song** starts over a tick after its end.
- **A tune** does too, and that tick is silent, as the end's own divisor is
  0 (`0cc8:016f`).
- **An effect or laugh** takes the speaker from the tune and stops the game
  while it plays: each bit is sent to the speaker, then the program waits
  (`0c9e:000a`) *(from the code)*.
- **How fast** is meant to be a bit every 60.33 microseconds, 16,576 a
  second. The game measures the PC to know how long to wait, then waits a
  seventh less, for what sending a bit takes (`0a04:01dc`)
  *(from the code)*. So a faster PC plays them faster and higher, up to a
  sixth: DOSBox played effect 2 at about 16,800 bits a second set to 1,500
  cycles, 18,500 at 3,000 and 18,900 at 9,000 *(confirmed)*.

| Effect | When | Confidence |
|---|---|---|
| 1 | The player is knocked down | from the code (`06d2:000b`) |
| 2, 3 | Blown up, and as the smoke clears | from the code |
| 4 | The phone's bomb, first | from the code (`086a:05e1`) |
| 5 | Falling through a trap door | from the code |
| 6 | A water balloon bursts | from the code |

The laughs go in pairs, a mouth open and shut, when the Noid has caught the
player (`02ba:0c36`) and on the phone *(from the code)*.

## In Reluva

- The data viewer's Sounds page plays all 40; `reluva-tool noid sounds`
  saves them.
- The sampled ones play at 16,576 bits a second, the speed the game aims
  for.

## Sources and checks

- **Where the facts come from:** the files, the code at the addresses given,
  and AdLib's published formats.
- **How it was checked:** against recordings of the game in DOSBox 0.74-3,
  each song and tune put in place of the street's in a copy: every register
  the songs write ([adlib-song.md](../../../common/audio/adlib-song.md#sources-and-checks)),
  and every note of the tunes
  ([pc-speaker.md](../../../common/audio/pc-speaker.md#sources-and-checks)).
  Effect 2 was found in the recordings bit for bit, by its shape.
- `noid.unit.pictures` tests the reader of the sampled sounds, and the
  `contents` step of `noid.gamedata` reads the game's.
