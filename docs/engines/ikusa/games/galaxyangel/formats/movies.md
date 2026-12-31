# Galaxy Angel: movies (`gadat1*.pak`)

> **Status:** partial · **Code:** none yet · **Checked on:** version 1.00, all 59 files · **Confidence:** confirmed unless marked

## Overview

The opening, the story's films and the endings: `Dat\gadat100.pak` to
`gadat132.pak`. They have the [archives'](archives.md) ending, but each is
one MPEG-1 film, its start scrambled so that other programs don't open it.

There are two sets of 29 with the same names, normal and high quality, of
which an install has one ([files.md](files.md#the-installer)), and
`gadat100.pak`, which every install has.

## Layout

An MPEG-1 program stream (ISO/IEC 11172), in packs of 2,048 bytes, with
one stream of video and one of Layer II sound, 44,100 Hz stereo.

| Files | Picture | Frames a second | Sound, kbit/s | Largest file |
|---|---|---|---|---|
| High quality | 640 x 480 | 24 | 384, but for one of 192 | 103,862,276 bytes |
| Normal | 320 x 240 | 24 | 192 | 46,823,428 bytes |
| `gadat100.pak` | 640 x 480 | 29.97 | 192 | 602,116 bytes |

### The scrambled start

`CDShow::CamouflageFile`, in `Iks2DGrp.dll` (0x62081e90). As 32-bit
numbers:

1. From 0x400 on, find the first number that isn't 0.
2. Exclusive-or each of the file's first 256 numbers with the one as far
   along from there.

Doing it again restores the file. In every file the search ends at 0x400
itself, in padding of 0xff bytes, so in effect the first 1,024 bytes are
inverted.

## Behaviour

From `CDShow`, in `Iks2DGrp.dll` (0x620818c7 on) *(from the code)*. To play
a movie, the game:

1. if its name ends in `.pak`, rewrites the file on the disk with its start
   restored, keeping its time;
2. has DirectShow play it (`RenderFile`), which finds what it is by what
   it holds, as its name says nothing;
3. if that fails, changes the start back and has another try, for a file
   that had been left restored;
4. scrambles it again at the end.

So the game's folder has to be one it can write to, and a game that is
stopped during a movie leaves it restored.

## In Reluva

`reluva-tool ikusa movies` lists them, with the scenes that show each.

Not played yet: Reluva has no MPEG-1 decoder. The game finds no DirectShow
and passes each movie over, without opening its file. Once they play, the
game mustn't change an imported file ([PLAN.md](../PLAN.md#risks)).

## Sources and checks

- **Where the facts come from:** `Iks2DGrp.dll`, and the files.
- **How it was checked:** a script restored all 59: each then starts as a
  program stream, with a pack at every 2,048 bytes of the first 65,536,
  and scrambling it again gives the original. The sizes and rates were
  read from each file's first sequence header, and the sound's by
  FFmpeg's `ffprobe`. No picture has been decoded yet.

## Open questions

- What the appendix calls each. The scripts' numbers are
  [`movie.tbl`'s](tables.md#movies-movietbl).
