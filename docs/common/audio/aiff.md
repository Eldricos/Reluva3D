# AIFF sounds

## What it is

AIFF and AIFF-C (`.aif`) are the Macintosh's sound files. Reluva reads them
in `src/audio/aiff.cpp` (`reluva::audio::decodeAiff`);
`reluva::audio::decodeSound` tells them from other sounds by their start.

## What Reluva supports

Mono and stereo, 8 or 16-bit PCM, or [IMA 4:1](ima4.md). Other
compressions, loops, markers and instruments aren't read.

## The format

Every number is big-endian.

- The file is a `FORM` chunk of type `AIFF` or `AIFC`. A chunk is a
  four-character id, a 32-bit size, the data, and a pad byte if that's odd.
- `COMM`: channels (16 bits), sample frames (32), bits a sample (16), and
  the rate as an 80-bit floating-point number. In an AIFF-C the compression
  follows: `NONE`, `ima4`... For `ima4` the frames are packets of 64.
- `SSND`: an offset and a block size (32 bits each), then the samples,
  signed ones.

## Sources and checks

- **Where the facts come from:** Apple's published *Audio Interchange File
  Format* 1.3 and the AIFF-C draft of 1991.
- **How it was checked:** `common.unit.audio` reads one of each kind made in code.
  The Crystal Key's AIFF files decode to FFmpeg's samples.
- **Confidence:** published.

## Used by

- **`ishell`**: The Crystal Key's sounds
  ([its README](../../engines/ishell/games/crystalkey/README.md)).
