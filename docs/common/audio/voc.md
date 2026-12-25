# Creative Voice files (`.voc`)

## What it is

The Sound Blaster's own sound files, which DOS and early Windows games
used. Read by `src/audio/voc.cpp` (`decodeVoc`).

## What Reluva supports

- 8- and 16-bit PCM, A-law and mu-law, mono and stereo.
- Silence and repeats: one without end becomes the sound's loop, others are
  written out. Markers and texts are passed over.

Creative's own ADPCM (codings 1 to 3 and 0x200) isn't read, nor is a file
whose rate or channels change on the way.

## The format

`Creative Voice File`, 0x1a, then the first block's place, a version and
its check (words). A block is its type (a byte), its size (3 bytes) and its
contents:

| Type | Contents |
|---|---|
| 0 | the end; it has no size |
| 1 | a sound: time constant, coding (a byte each), data |
| 2 | more data for the sound before |
| 3 | silence: samples less 1 (a word), time constant |
| 4, 5 | a marker, a text |
| 6, 7 | the start of a repeat, with how many more times (0xffff for ever); its end |
| 8 | for the next sound block, instead of its own: a 16-bit time constant, coding, 1 for stereo |
| 9 | a sound: rate (32 bits), bits, channels, coding (a word), 4 bytes, data |

A time constant is 256 - 1,000,000 / rate. Block 8's is
65,536 - 256,000,000 / (rate x channels). The codings read are 0 (8-bit
PCM), 4 (16-bit), 6 (A-law) and 7 (mu-law).

## Sources and checks

- **Confidence:** published: the format as Creative's Sound Blaster
  developer kit describes it, widely reprinted.
- **Checked** by `common.unit.midi`, and by hand against FFmpeg 6 on files
  it had written in each of the four codings.

## Used by

- [Dark Forces](../../engines/jedi/games/darkforces/formats/voc.md): all of
  its sounds and speech.
- `audio::decodeSound` takes them, for any engine.
