# The Audio Compression Manager

## What it is

`src/emulation/x86/acm.{h,cpp}`: Windows' `MSACM32.dll`, by which a program
converts waves from one format to another, for programs run in the
[x86 emulator](README.md).

## What Reluva supports

- Three drivers: a converter between PCM formats (8 or 16 bits, one channel
  or two, any rate), and the [ADPCM codecs](../audio/adpcm.md), Microsoft's
  and IMA's, both ways between them and PCM of the same rate and channels.
- **MPEG Layer-3**, on a machine with it (`MediaLibraries::Machine::mp3Codec`,
  as Windows 98 and later have Fraunhofer's): a fourth driver, a codec of
  format tag 0x55 that only decodes, to PCM of 8 or 16 bits of the same rate
  and channels ([MP3](../audio/mp3.md)). Without it, as on Windows 95, the
  three alone are listed and MP3 is a format no driver knows.
- Listing drivers, format tags and formats, their details, and suggesting a
  format.
- Streams: opened or only asked about, sizes, headers, conversion in whole
  blocks or to the end, and what they tell a function, window or event.
- **Not supported:** other codecs (GSM, TrueSpeech), encoding MP3, filters, drivers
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

### MP3

- **Formats:** an `MPEGLAYER3WAVEFORMAT` (30 bytes) is one of one channel or
  two, at one of MPEG's nine rates, with its bytes a second given. Its bits
  a sample, ID, padding flags and block size aren't asked about, as the
  frames say what they are *(inferred)*. Its standard formats are eight of
  Reluva's own: 8, 11.025, 22.05 and 44.1 kHz, mono and stereo, at 8, 16,
  32 and 64 kbit/s a channel, a frame to a block, each block as long as
  its frames are without padding (144 x bitrate / rate bytes at MPEG-1's
  rates, as the documentation has it, and 72 x at the lower ones, whose
  frames hold half the samples), and an ID of `MPEGLAYER3_ID_MPEG`,
  padding as ISO's and no delay.
- **Suggested** is 16-bit PCM of the same rate and channels; nothing is
  suggested from PCM to MP3, and a stream that way isn't possible
  (`ACMERR_NOTPOSSIBLE`).
- **Converting:** the stream keeps what isn't a whole frame yet, and the
  bit reservoir, from one `acmStreamConvert` to the next, so a wave cut
  anywhere decodes as it would whole. The source is taken 256 bytes at a
  time until what it decodes to fills the destination; what's taken counts
  as used (`cbSrcLengthUsed`) whether it's decoded yet or kept, and PCM the
  destination had no room for comes first the next time *(inferred: the
  documentation leaves the rule to the driver)*. `ACM_STREAMCONVERTF_END`
  decodes what's kept, as the "pending instance data" the documentation
  says it returns; `START` drops it; `BLOCKALIGN` changes nothing, as no
  part of a frame is left to the program.
- **Sizes:** for a source, room for one frame more than its blocks hold,
  for a frame begun in the buffer before may end in it; for a
  destination, the whole blocks its PCM fills. A stream of frames longer
  than its block (one whose bitrate changes) may need more; what doesn't
  fit is kept, not lost.

## Sources and checks

- **Where the facts come from:** Microsoft's documentation of the Audio
  Compression Manager's functions, of `MPEGLAYER3WAVEFORMAT` (its fields,
  `cbSize` of 12, `MPEGLAYER3_ID_MPEG`, the padding flags and a block's
  size as frames of 144 x bitrate / rate bytes) and of `acmStreamConvert`'s
  flags; the structures and numbers are the Windows SDK's `msacm.h` and
  `mmreg.h` (`MPEGLAYER3_ID_MPEG`'s 1 checked against Microsoft's Win32
  metadata, as microsoft/windows-rs publishes it). MPEG's rates and frame sizes are its standards'
  ([MP3](../audio/mp3.md)). That Windows 98 is the first to have an MP3
  codec is from memory, not checked against a copy *(guessed)*.
- `common.unit.acm` lists the drivers and formats, compresses a wave and
  decompresses it again with each codec, converts PCM's rate, bits and
  channels, and hears of a stream's progress. Its "no mp3" case checks a
  machine without the decoder lists three drivers and refuses MP3; "mp3
  formats" lists the fourth, its tag and formats, and what's suggested and
  refused; "mp3 conversion" decodes the test tone at once, in pieces of 1,
  13, 104 and 500 bytes and into 100 bytes at a time, each the same as
  `decodeMp3` gives.
- No game that uses it has been tried.
- **Confidence:** published unless marked.

## Used by

- Every program given [the media libraries](media-libraries.md).
