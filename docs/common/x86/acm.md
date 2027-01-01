# The Audio Compression Manager

## What it is

`src/emulation/x86/acm.{h,cpp}`: Windows' `MSACM32.dll`, by which a program
converts waves from one format to another, for programs run in the
[x86 emulator](README.md).

## What Reluva supports

- Three drivers: a converter between PCM formats (8 or 16 bits, one channel
  or two, any rate), and the [ADPCM codecs](../audio/adpcm.md), Microsoft's
  and IMA's, both ways between them and PCM of the same rate and channels.
- Listing drivers, format tags and formats, their details, and suggesting a
  format.
- Streams: opened or only asked about, sizes, headers, conversion in whole
  blocks or to the end, and what they tell a function, window or event.
- **Not supported:** other codecs (MP3, GSM, TrueSpeech), filters, drivers
  of the program's own, the format-choosing dialogue, and the functions
  that take Unicode text.

## How it works

- Each conversion is done before `acmStreamConvert` returns, in an
  asynchronous stream too, which is then told at once.
- A driver's ID is also its handle, and the drivers' IDs and names are
  Reluva's own.
- Resampling is by straight lines between samples, and carries its place on
  from one buffer to the next *(inferred)*.
- What's converted is suggested as PCM of 16 bits, and PCM as itself; a
  codec's block is as large as its description recommends *(inferred)*.
- One conversion can't go from one codec to the other, or change the rate
  as it decodes: it takes a second, by way of PCM.

## Sources and checks

- **Where the facts come from:** Microsoft's documentation of the Audio
  Compression Manager's functions; the structures and numbers are the
  Windows SDK's `msacm.h` and `mmreg.h`.
- `common.unit.acm` lists the drivers and formats, compresses a wave and
  decompresses it again with each codec, converts PCM's rate, bits and
  channels, and hears of a stream's progress.
- Galaxy Angel decodes all its sound by it, both codecs; what was heard was
  the same as the files' own sound, as FFmpeg's program decodes it
  ([sound.md](../../engines/ikusa/games/galaxyangel/systems/sound.md)).
- **Confidence:** published unless marked.

## Used by

- **`ikusa`**: Galaxy Angel's music, voices and effects.
- Every program given [the media libraries](media-libraries.md).
