# The Haunting of Majesty Manor: sound

> **Status:** partial · **Code:** none yet · **Checked against:** the files only · **Confidence:** confirmed unless marked

## Overview

43 sounds, 17 minutes in all: 7 of music, 19 that play in the rooms and 17
effects.

## How it works

### The files

Ogg Vorbis, in `ghost_hunter/data/audio/`: `music/`, `ambient/` and
`efx/`. 41 are at 44,100 Hz and 2 at 48,000; 24 are mono and 19 stereo.

All were made by an encoder of October 2000 (`Xiphophorus libVorbis I
20001031`), which writes the curve of each block's loudness as **floor type
0**. Encoders since write type 1, and many decoders have only that.

### How scripts name them

`audioSetup.cs` gives each file a name (`AudioProfile`) and a kind
(`AudioDescription`):

| Kind | Sounds | Repeats |
|---|---|---|
| `MainThemeMusic` | 1 | Yes |
| `BackgroundMusic` | 6 | No |
| `RoomAudio` | 19 | No |
| `SoundEFX` | 17 | No |

Every file has a name, and every name a file. All are at full volume,
before the player's settings.

## In Reluva

None can be played yet. `third_party/stb`, which decodes Reluva's other Ogg
Vorbis files, hasn't got floor type 0 and refuses all 43.
[The plan](../PLAN.md#phases) has a decoder of our own in phase 2.

## Sources and checks

- **Where the facts come from:** the files' own headers, and the scripts,
  read by a script of ours. The format is published by the Xiph.Org
  Foundation, as the *Vorbis I specification*.
- **How it was checked:** stb_vorbis was given each file. FFmpeg, run as a
  program, decodes 42 with nothing to say, and has an error to report in
  one, `thunder09.ogg`.

## Open questions

- **What the original does with `thunder09.ogg`.** The computer it was run
  on had no sound.
