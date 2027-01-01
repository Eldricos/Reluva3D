# Galaxy Angel: movies (`gadat1*.pak`)

> **Status:** decoded · **Code:** `src/engines/ikusa/galaxyangel/formats/movie.cpp` · **Checked on:** version 1.00, all 59 files · **Confidence:** confirmed unless marked

## Overview

The opening, the story's films and the endings: `Dat\gadat100.pak` to
`gadat132.pak`. They have the [archives'](archives.md) ending, but each is
one MPEG-1 film, its start scrambled so that other programs don't open it.

There are two sets of 29 with the same names, normal and high quality, of
which an install has one ([files.md](files.md#the-installer)), and
`gadat100.pak`, which every install has.

## Layout

An MPEG-1 program stream ([mpeg1.md](../../../../../common/video/mpeg1.md)), in packs of 2,048 bytes, with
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

From `CDShow`, in `Iks2DGrp.dll` (0x620817e0 on) *(from the code)*. To play
a movie, the game:

1. if its name ends in `.pak`, rewrites the file on the disk with its start
   restored, keeping its time;
2. has DirectShow play it (`RenderFile`) in a window that fills the
   game's, which finds what it is by what
   it holds, as its name says nothing;
3. if that fails, changes the start back and has another try, for a file
   that had been left restored;
4. scrambles it again at the end.

So the game's folder has to be one it can write to, and a game that is
stopped during a movie leaves it restored. If it can't write to the file
it goes on with step 2 all the same.

The frames stop while a movie plays. It ends when DirectShow says so, by a
message to the game's window (0x4846), or at Esc or a click if the script
lets it be left (`GA.exe`, 0x412db2 to 0x413455). Its volume is
`IBasicAudio`'s.

The publisher's logo, `gadat100.pak`, plays as the game starts. A new game
plays number 2, then 1, the opening *(confirmed)*.

## In Reluva

`reluva-tool ikusa movies` lists them, with the scenes that show each.

`reluva-tool ikusa films` decodes them all, or writes one picture as a PNG.

The program plays them itself, with Reluva's
[DirectShow](../../../../../common/x86/directshow.md) under it. An imported
file mustn't change, so the movies are read-only to the game
([PLAN.md](../PLAN.md#decisions)), and the host restores each one's start
once DirectShow has read it (`restoreMovie`). Nothing of them is copied to
the folder of the saves.

## Sources and checks

- **Where the facts come from:** `Iks2DGrp.dll`, and the files.
- **How it was checked:** a script restored all 59: each then starts as a
  program stream, with a pack at every 2,048 bytes of the first 65,536,
  and scrambling it again gives the original. The sizes and rates were
  read from each file's first sequence header, and the sound's by
  FFmpeg's `ffprobe`. Every picture of the 59 is FFmpeg's, within rounding
  ([mpeg1.md](../../../../../common/video/mpeg1.md#sources-and-checks)).
- **In the game:** the logo and movies 2 and 1, in Reluva's window. At three
  moments the picture was the file's for the time since it started, and the
  sound, kept in a file, was the file's own sound at full volume. After a pause
  both went on from where they were, having waited as long as each other to
  within a twentieth of a second.

## Open questions

- What the appendix calls each. The scripts' numbers are
  [`movie.tbl`'s](tables.md#movies-movietbl).
