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

`thunder09.ogg` has a fault in its last block, the 165th: the second
channel's floor names codebook 1 of a list with only a codebook 0. That
channel is silent in the block and the first plays on. It can't be heard,
as the thunder has faded to almost nothing by then.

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

The data viewer's sounds page plays them, and `reluva-tool tgb check`
decodes them all. `third_party/stb`, which decodes Reluva's other Ogg
Vorbis files, hasn't got floor type 0 and refuses all 43, so
[a decoder of our own](../../../../../common/audio/vorbis.md) reads them.
The game's use of them is phase 8 of [the plan](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** the files' own headers, and the scripts,
  read by a script of ours. The format is published by the Xiph.Org
  Foundation, as the *Vorbis I specification*.
- **How it was checked:** stb_vorbis was given each file. Our decoder's
  output was compared with that of Xiph's own, libvorbis 1.3.7, run as a
  program: all 43 are as long, and no sample differs by more than 1 of
  16-bit sound, but in `theme_choir`, `theme_orchestra` and
  `theme_creepyThumping`, where at most one in 900 differs by 2 or 3.
  FFmpeg 6.1.1 gives the same, but leaves out 128 samples of 8 short ones.
  The fault in `thunder09.ogg` is the only one of its kind in the 43;
  FFmpeg reports it too.

## Open questions

- **Whether the original plays `thunder09.ogg`'s last block the same way.**
  The computer it was run on had no sound.
