# MP3

## What it is

`src/audio/mp3.{h,cpp}`: MPEG audio, layers I to III, decoded with
minimp3 (`third_party/minimp3`, public domain). `decodeMp3` decodes a file
whole; `Mp3Stream` decodes a stream handed over in pieces, as Windows'
[Audio Compression Manager](../x86/acm.md) and [wave mapper](../x86/wave-out.md)
are given it.

## What Reluva supports

- MPEG-1, MPEG-2's lower rates and MPEG 2.5, one channel or two, at any
  bitrate; an ID3v2 tag at a file's start is passed over.
- **`Mp3Stream`:** a frame is decoded as soon as it's whole, the bit
  reservoir and the filters' state carried on from the frame before, so a
  stream cut anywhere gives the samples the whole of it gives
  `decodeMp3`. What isn't a whole frame yet is kept for the next piece; at
  the end (`finish`) what's left is decoded if it's a frame, and dropped if
  it isn't.
- In WAVE files and AVI films, as format 0x55 ([WAV](wav.md)).
- **Not supported:** free-format streams (bitrate index 0) in `Mp3Stream`;
  a file whose rate or channels change partway (`decodeMp3` refuses it, and
  `Mp3Stream` drops the frames that differ from the first).

## The format

A stream is a row of frames, each with a 4-byte header: 11 or 12 bits of
sync, the version (MPEG-1, MPEG-2 or 2.5), the layer, the bitrate and
sample rate by their numbers in tables, a padding bit, and the channels.

| Version | Rates (Hz) | Layer III samples a frame | Layer III frame bytes |
|---|---|---|---|
| MPEG-1 | 32000, 44100, 48000 | 1152 | 144 x bitrate / rate, + 1 when padded |
| MPEG-2 | 16000, 22050, 24000 | 576 | 72 x bitrate / rate, + 1 when padded |
| MPEG 2.5 | 8000, 11025, 12000 | 576 | as MPEG-2's |

A Layer III frame's audio may begin in the frames before it (the bit
reservoir: its side information says how many bytes back), so frames can't
be decoded on their own from a stream's middle.

### Finding the frames as they come

`Mp3Stream` gives minimp3 one frame at a time, exactly its bytes, which
minimp3 decodes as it would that frame in the whole stream. It finds the
frames itself, by the rules minimp3 uses given the whole:

- A frame whose header agrees with the last frame's is taken once it's
  whole.
- Any other (the first, or one after something that isn't a frame) is
  taken only if the next frame's header follows it and agrees, or if it
  ends the stream exactly. Until that header has come, it waits.
- Bytes that aren't a frame's header are passed over one at a time.

minimp3 given a whole file also checks the header after a frame that
follows the last; so a last frame with other bytes after it (an ID3v1 tag)
is decoded by `Mp3Stream` and not by `decodeMp3`.

## Sources and checks

- **Where the facts come from:** the frame layout and sizes are ISO/IEC
  11172-3 (MPEG-1 audio) and 13818-3 (MPEG-2's lower rates). MPEG 2.5 is
  Fraunhofer's extension, which isn't in either; minimp3 reads it. How
  minimp3 finds frames is read from its source.
- **How it was checked:** `common.unit.audio`'s "mp3" case decodes a tone
  (`tests/common/data/tone440_mp3.h`, made with FFmpeg's LAME encoder, as
  the file says) and checks its rate, length and pitch; "mp3 stream" feeds
  `Mp3Stream` the tone in pieces of 1, 7, 100, 104, 333 bytes and whole,
  and gets every sample `decodeMp3` gives, with each frame out before the
  end; and decodes it from a WAVE file.
- **Confidence:** published.

## Used by

- `audio::decodeSound`, and so every engine that reads sound files: MP3
  files, and MP3 in WAVE files and films.
- [The Audio Compression Manager](../x86/acm.md) and
  [the wave mapper](../x86/wave-out.md).
