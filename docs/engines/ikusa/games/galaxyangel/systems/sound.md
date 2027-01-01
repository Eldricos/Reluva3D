# Galaxy Angel: sound

> **Status:** partial · **Code:** `src/emulation/x86/directx/dsound.cpp` and `src/emulation/x86/acm.cpp` · **Checked against:** the program, run in Reluva's x86 emulator, and the archives' own sounds · **Confidence:** from the code unless marked

## Overview

Music, voices and effects are waves in three
[archives](../formats/archives.md), nearly all of them ADPCM. `IksSnd.dll`
plays them all the same way, through DirectSound 8, with the Audio
Compression Manager to decode them. Addresses are in `IksSnd.dll` unless
another file is named.

## How it works

### Playing a sound

- The card is opened at the priority level (0x620433af). Each sound has a
  buffer of its own, mixed in software, with volume and notifications
  (0x62041b41 to 0x62041b69), and is decoded to plain samples as it goes.
- A sound of up to a second has a buffer that holds all of it. A longer one
  has a buffer of a second, filled half at a time (0x62041a5d).
- A notification stands one sample before the end of each half
  (0x62041c57). A thread wakes every 8 ms (0x62043585), looks at every
  sound in turn, and writes again each half that has been played.
- A looped sound that ends within a half is wound back and goes on in the
  same half, so there's no gap (0x62042087). One that isn't has silence
  after it.
- At its end the window is posted message 0x4853, by which `GA.exe` knows
  the sound is over (0x62042ed6; 0x403560 in `GA.exe`).

### Volume

In hundredths of a decibel, from 0 down to -4700, which counts as silent.
The settings have five steps for each kind of sound, and mute. `GA.exe`
keeps them in three tables (0x4d2a5c, 0x4d2a8c and 0x4d2abc), and the
recordings have them *(confirmed)*:

| | Mute | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|---|
| Music | -4700 | -3050 | -2151 | -1389 | -879 | -700 |
| Voices | -4700 | -2520 | -1630 | -868 | -358 | -179 |
| Effects | -4700 | -3008 | -2109 | -1327 | -837 | -658 |

The fifth is what a new game starts with.

### Fades

A fade goes between -4700 and the sound's volume by a sine of the time
gone, over a quarter of a turn, set again every 8 ms (0x62042cc0). As it is
a sine of decibels, most of a fade out is heard at its start. One that
gets to the bottom sets the volume to -10000 and can stop the sound.

### When each is heard

- The title screen's music is `title.wav`. After about 99 seconds with
  nothing pressed it fades, the screen turns white, and the title starts
  again, with no movie between *(seen, not traced)*.
- The settings screen plays `BGM_A01.wav`, and a voice or an effect, named
  in `config.tbl`, at each step picked for it.
- A script's `\BGM` starts or stops music by its number in
  `adv_sound.tbl`: `\BGM(1,034,3,0,0)` starts number 34, and
  `\BGM(0,020,3,2.0,0)` fades out what plays over two seconds *(confirmed)*.

## In Reluva

The program's own code does all of the above, with Reluva's
[DirectSound](../../../../../common/x86/dsound.md) and
[Audio Compression Manager](../../../../../common/x86/acm.md) under it.
The card's output goes to Reluva's mixer, where the launcher's master
volume applies. When the window loses focus the sound stops with the
program, and goes on from the same place.

`reluva-tool ikusa run <game folder> -fixed-clock 200000 -wav <file>` keeps
what the game plays. The number matters: far fewer instructions to a
millisecond make a PC too slow to keep its sound fed.

## Sources and checks

- **Where the facts come from:** `IksSnd.dll` and `GA.exe` of version 1.00,
  disassembled, and the program as Reluva runs it.
- **How it was checked:** what it played was compared with the archives'
  sounds, as FFmpeg's program decodes them.
  - On a fixed clock, from the title screen to the first conversation: the
    title's music, the prologue's (`BGM_A15.wav`), six voices and two
    effects are the archives' own, at the volumes above, and play on without
    a gap or a jump. A voice cut off by a click fades in a tenth of a second.
  - In Reluva's window, read at a sound card's pace: the title's music and
    two voices the same, and a voice paused for four seconds goes on from
    where it stopped.
  - On the settings screen: each step's volume.
  - The settings' music comes round after its 84.9 seconds with no gap.
  - In the first battle: its music (`BGM_S02.wav`, at a gain of 0.45) plays
    on in step with its file beneath the effects, and one effect was found
    among them. With so many at once the sum goes past 16 bits now and then
    and is cut there, as Windows' mixer does *(inferred)*.
  - The [game-files test](../TESTING.md#the-game-files-test) keeps
    checksums of these on a fixed clock.

## Open questions

- How it sounds to a person, and beside the original: nobody has listened
  to either.
- What the other values of `\BGM` and `\Se` are.
- Sounds placed in space: the library can make such buffers (0x62041b4a),
  and whether the battles use them hasn't been looked at.
