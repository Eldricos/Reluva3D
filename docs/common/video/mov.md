# QuickTime movies (`.mov`)

## What it is

Apple's movie files, which many CD-ROM games brought to Windows 3.1 along
with QuickTime for Windows. Read by `src/video/mov.cpp`
(`reluva::mov::Decoder`), whose methods are much as the [AVI](avi.md)
reader's.

## What Reluva supports

- The first video track, with the time of each frame, in
  [Cinepak](cinepak.md) or uncompressed (`raw `): 1, 2, 4 and 8 bits, in
  colours or greys, 16, 24 and 32.
- The first sound track, read whole: PCM of 8 and 16 bits (`raw `, `twos`,
  `sowt`), Apple's IMA ADPCM (`ima4`), and A-law and mu-law; mono or stereo.
- The tables before the movie's data or after it.

Left out:

- the Animation (`rle `), Video (`rpza`) and Graphics (`smc `) codecs: a
  movie in one loads, and `videoCodec()` names it;
- MACE sound, edit lists (a track plays from its start), tables compressed
  as QuickTime 3 could, files over 4 GB, and movies whose data is in another
  file or whose tables are in a Macintosh resource fork: a movie made for
  Windows has everything in one place.

## The format

Big-endian, in atoms: a 32-bit size, these 8 bytes included (0 for the
rest of the file, 1 for a 64-bit size after the type), a four-character
type, and contents, often more atoms. `mdat` holds the frames and sound,
`moov` says where:

| Atom | In | What |
|---|---|---|
| `trak` | `moov` | a track |
| `mdhd` | `trak`, `mdia` | units of time to a second, at 12 |
| `hdlr` | the same | its kind, at 8: `vide` or `soun` |
| `stbl` | the same, `minf` | the tables below |
| `stsd` | `stbl` | the codec; a picture's size, depth and colours; a sound's channels, bits and rate |
| `stts` | `stbl` | how many samples last how long |
| `stsz` | `stbl` | the samples' sizes: one for all, or a table |
| `stco` | `stbl` | where in the file each chunk of samples is |
| `stsc` | `stbl` | from which chunk on there are how many samples to one |

A picture's depth over 32 is of greys: 40 is 8 bits. Its colour table is in
its description if the table's id is 0; else it's the Macintosh's own.
That has 255 colours and black: a cube of 6 levels of red, green and blue
from white down, and ten more levels each of red, green, blue and grey. For
2 and 4 bits Reluva takes greys *(guessed)*.

A sound's samples are counted as if it weren't compressed, but where its
compression ID is −2 (QuickTime 4.1 and later) they are packets. An IMA
packet is 34 bytes for 64 samples of one channel, left first: 9 bits of the
sample before, 7 of the step's index, then the codes, low half first.

## Sources and checks

- **Confidence:** published:
  [Apple's QuickTime File Format](https://developer.apple.com/documentation/quicktime-file-format)
  and [Technical Note TN1081](https://developer.apple.com/library/archive/technotes/tn/tn1081.html)
  for the IMA packets.
- **Checked** by `common.unit.video` on movies built in the test, and by hand
  against FFmpeg 6.1.1: Cinepak, uncompressed frames of 1, 8, 16, 24 and 32
  bits, the Macintosh's colours, 8-bit greys, and sound in `twos` (both
  widths), `sowt`, `raw `, `ulaw` and `ima4` came out the same, every pixel
  and every sample. No game's movie has been tried.
- **Tool:** `reluva-tool mov-frames <file.mov> [folder] [frames... | all]`
  writes a movie's sound as a WAV and its frames as TGA files.

## Used by

- No engine yet.
