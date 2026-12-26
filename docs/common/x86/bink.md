# Bink's player (`binkw32.dll`)

## What it is

`src/emulation/x86/bink.{h,cpp}` (`x86::Bink`): a stand-in for RAD Game
Tools' `binkw32.dll`, which games of the time shipped beside themselves
to play their Bink movies. The movies are decoded by Reluva's own
[Bink decoder](../video/bink.md) and copied into the program's memory in
the pixel layout it asks for. For programs run in the
[x86 emulator](README.md); a host adds it as it does Winsock, as it
isn't Windows' or DirectX's.

The `awe` engine's `awe::BinkDll` (`src/engines/awe/formats/bink_dll.h`)
is another thing: it runs a game's own `binkw32.dll` in the interpreter,
to check the decoder against RAD's, and is kept apart.

## What Reluva supports

The ten functions a game of version 1.8's time calls to play a movie
through Direct3D 9, by their exported names:

| Function | What it does here |
|---|---|
| `_BinkOpen@8` (name, flags) | Reads the whole file by its Windows path, and opens it; 0 if there's no such file or it isn't a Bink movie Reluva reads (revisions f to i). The flags aren't looked at: a name is always a file's |
| `_BinkClose@4` | Closes it and stops its sound |
| `_BinkWait@4` | 1 while the frame to show next isn't due yet, else 0 |
| `_BinkDoFrame@4` | Decodes the frame to show next, if it isn't already, with the frames between; 0 |
| `_BinkNextFrame@4` | On to the next frame; after the last, frame 1 again |
| `_BinkCopyToBuffer@28` (bink, dest, pitch, height, x, y, flags) | Copies the frame last decoded to `dest`, its corner at (x, y), as far as `height` rows; 0, or 1 if nothing was copied |
| `_BinkDX9SurfaceType@4` | The surface type of an `IDirect3DSurface9`, by its format (below) |
| `_BinkSetVolume@12` (bink, track, volume) | The movie's sound's volume, 32,768 its full level |
| `_BinkSetSoundSystem@8` (open, param) | Whether movies opened after it have sound: with any `param` but 0; 1 |
| `_BinkOpenDirectSound@4` | Only named, as the first argument of `BinkSetSoundSystem`; 0 if called |

- **The `BINK` structure** `BinkOpen` returns is in the program's memory,
  256 bytes, with `Width` (+0x00), `Height` (+0x04), `Frames` (+0x08) and
  `FrameNum` (+0x0c), the frame to show next counted from 1; the rest is
  zero. `FrameNum`'s place and its count from 1 are *(inferred)* from
  the loop that plays Star Trek: Legacy's movies, which stops when it
  equals `Frames`.
- **Surface types:** `BINKSURFACE24` (1), `24R` (2), `32` (3), `32R` (4),
  `32A` (5), `32RA` (6), `4444` (7), `5551` (8), `555` (9), `565` (10),
  `YUY2` (13) and `UYVY` (14), in the low 28 bits of the flags; the top
  bit, `BINKSURFACECOPYALL`, is taken as it is, every pixel being
  copied anyway. 8-bit palettized, `655`, `664` and `YV12` aren't
  copied.
- **`BinkDX9SurfaceType`** calls the surface's `GetDesc` and gives
  R8G8B8 1, A8R8G8B8 5, X8R8G8B8 3, R5G6B5 10, X1R5G5B5 9, A1R5G5B5 8,
  A4R4G4B4 7, `YUY2` 13 and `UYVY` 14; any other format, or a surface
  that can't say, all ones, which copies nothing *(guessed)*: what RAD's
  gives for those isn't documented.
- **Not stood in for:** binkw32's other exports: seeking (`BinkGoto`),
  pausing, `BinkCopyToBufferRect`, sound tracks chosen, errors, the
  summary, and the other surface APIs' types. A program that imports one
  stops there.

## How it works

- **Timing:** frame n is due (n − 1) frames' time after the first
  `BinkWait`, by the process's clock, at the movie's own rate. After the
  last frame, frame 1 is due a frame later. Frames are never skipped: a
  program late to decode falls behind. Whether RAD's skips frames to keep
  up isn't known *(guessed)*.
- **Decoding** is sequential: a frame asked for before the last decoded
  rewinds the movie to its first, as its only key frame may be.
- **Colours:** RGB types are converted as `binkw32.dll`'s MMX path does
  ([bink.md](../video/bink.md#video)); 16-bit types keep each channel's
  top bits *(guessed)*. 32-bit types without alpha have 255 in the fourth
  byte, and `32A` the movie's alpha plane or 255. YUY2 and UYVY are the
  decoded planes, each chroma sample for its 2 × 2 pixels.
- **Sound:** a movie opened with a sound system set, and a mixer given,
  plays its first audio track as each frame is decoded, through a stream
  on the mixer, as an effect. A volume above 32,768 plays at full
  volume, as the mixer can't make a sound louder.
- **Threads:** a program may decode on one thread and copy on another;
  each call holds a lock.

## Sources and checks

- **Where the facts come from:** the published descriptions of RAD Game
  Tools' Bink API (the functions, their arguments, the surface types'
  names and numbers, the volume's scale), and what Star Trek: Legacy's
  code does with them
  ([sound-and-movies.md](../../engines/stlegacy/research/sound-and-movies.md#how-the-pc-build-shows-them)).
  Seen running Murder on the Orient Express's own DLL
  ([bink.md](../video/bink.md#sources-and-checks)): the `BINK`
  structure's first three fields, types 3, 5 and 13 and
  `BINKSURFACECOPYALL`. The other types' numbers aren't checked against
  a DLL. No RAD code was read, nor Star Trek: Legacy's `binkw32.dll`
  but for its exports' names.
- **How it was checked:** `tests/common/binkw32.cpp`
  (`common.unit.binkw32`) plays a movie written by the test: opening and
  the fields, a file missing, the frames due by the clock, a copy at a
  pitch and an offset as 32-bit with alpha checked against the decoder's
  own conversion and as YUY2 against its planes, a type not copied, the
  round to frame 1 and its time, calls after closing; the surface types
  from a surface made in the test; and the sound, with and without a
  sound system, its volume, and stopped on closing. Each check was
  broken once to see it fail.
- **Confidence:** published unless marked.

## Used by

- **`stlegacy`**: Star Trek: Legacy's movies, the hosted program's
  ([running.md](../../engines/stlegacy/systems/running.md#what-the-program-calls)).
