# The Haunting of Majesty Manor: sound

> **Status:** done · **Code:** `src/engines/tgb/sound.cpp` · **Checked against:** the files, what the original gives OpenAL, and a recording of it · **Confidence:** confirmed unless marked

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

### Playing them

What the scripts' functions do *(seen, not traced)*:

- **`alxPlay`** starts a sound by its name, and gives its number: 1 for the
  first that starts, 2 for the next. One that repeats has the highest bit
  set too, so its number is below 0. The same sound can play more than
  once at a time.
- **It gives 0,** and counts nothing, for an unknown name, no file, no
  kind, a kind at volume 0, before `OpenALInitDriver` or after
  `OpenALShutdownDriver`; and for a sound that doesn't repeat, if its
  channel is at 0.
- **A repeating one whose channel is at 0** gets its number, but waits. It
  begins once the channel is raised. After that, it goes on at 0 too.
- **`alxIsPlaying`** is false for one that waits, and once it's over.
  Deleting its name or its kind doesn't stop it.
- **`alxStop`** and **`alxStopAll`** stop them. An unknown number does
  nothing.
- **`alxSetChannelVolume`** takes 0 to 1, and what's playing follows at
  once. There are 32 channels, all at 1 to begin with.

Up to 16 play at a time. With more, one is dropped. The game never has so
many.

### How loud

A sound's volume is its kind's times its channel's. The program doesn't
use it as it is, but by a table of its own, in 128 steps *(seen, not traced)*:

| Volume | 0.25 | 0.5 | 0.8 | 0.9 | 1 |
|---|---|---|---|---|---|
| Part of full loudness | 0.053 | 0.123 | 0.29 | 0.41 | 1 |

`alxListenerf` sets the loudness of everything: `AL_GAIN_LINEAR` by the
same table.

**A mono sound** is then played on each side at √½ of its loudness, 3 dB
below a stereo one, which is played as it is *(seen, not traced)*. The
game's `OpenAL32.dll` does this, a version by Creative of 2001. So the
theme is louder than the four songs, which are mono.

| Channel | What | The player's slider |
|---|---|---|
| 2 | Effects | Sound effects |
| 3 | Rooms | Room sounds |
| 4 | Songs | Music |
| 5 | The theme | Music |

The CD's settings have them all at 0.8.

### When the game plays them

All by its scripts, mostly `audioControls.cs` *(from the code)*:

- **The theme** plays on the title and the menu, over and over. In the
  choice of rooms it stays for a second, then fades away over 4.
- **Songs** 1, 2 and 3 then play in turn, with 2 seconds between them. In
  the attic's rounds it's the fourth, again and again.
- **A room** has sounds of its own, in a fixed order, each 45 to 95 seconds
  after the last.
- **Thunder** comes from the 10th day on, a minute or two after a room is
  entered. In the attic's rounds it's after 15 or 30 seconds.

## In Reluva

`SoundBoard` (`src/engines/tgb/sound.cpp`) is the functions and the two
classes.

- **What's playing goes by the game's time,** and each sound's length by
  its headers. So a game without sound, such as a test, does the same as
  one that's heard.
- **Sounds are decoded on another thread,** and begin once they're ready.
  The original stops for up to a second to decode a song.
- **A mono sound** is at √½ on each side, as the original's.
- **The table** is ten points with straight lines between them (Reluva's
  own), within about a decibel of the original's from 0.15 up.
- **The launcher's volume** comes on top of the game's.
- Any number can play at a time.

The data viewer's sounds page plays them, and `reluva-tool tgb check`
decodes them all. `third_party/stb`, which decodes Reluva's other Ogg
Vorbis files, hasn't got floor type 0 and refuses all 43, so
[a decoder of our own](../../../../../common/audio/vorbis.md) reads them.

## Sources and checks

- **Where the facts come from:** the files' own headers, and the scripts,
  read by a script of ours. The format is published by the Xiph.Org
  Foundation, as the *Vorbis I specification*. What the functions do is
  from scripts of ours in the original, with an `OpenAL32.dll` of ours in
  the place of the game's, which wrote down each call with its volume
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#methods)).
- **How it was checked:** stb_vorbis was given each file. Our decoder's
  output was compared with that of Xiph's own, libvorbis 1.3.7, run as a
  program: all 43 are as long, and no sample differs by more than 1 of
  16-bit sound, but in `theme_choir`, `theme_orchestra` and
  `theme_creepyThumping`, where at most one in 900 differs by 2 or 3.
  FFmpeg 6.1.1 gives the same, but leaves out 128 samples of 8 short ones.
  The fault in `thunder09.ogg` is the only one of its kind in the 43;
  FFmpeg reports it too.
- `tests/engines/tgb/data/scripts/sounds.cs` logs the same in both.
- **A whole game** asked for the same sounds in both, in the same order,
  but for which thunder it is, and songs, which go by the clock
  ([days.md](days.md#sources-and-checks)).

- **The game's `OpenAL32.dll`** was given two tones of 16,000 by a program
  of ours, and what it played recorded: the mono one was 11,314 on each
  side, the stereo one 16,000.
- **A recording of the original**
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#sources)) has the
  same: 23 of the longer sounds are clear in it, and the mono ones are
  nearly 3 dB below the stereo. The theme fades as the script and the table
  say, within 2.5% of its full loudness. The three songs follow one another
  in the script's order for 2 hours and 28 minutes, each from half a second
  sooner to 13 seconds later than the script's time.

## Open questions

- **Whether the original plays `thunder09.ogg`'s last block the same way.**
  The computer it was run on had no sound, and the recording's is too
  coarse to tell.
