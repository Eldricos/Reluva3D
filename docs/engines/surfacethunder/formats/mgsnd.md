# Battleship: Surface Thunder: sounds and music (`.mgSnd`, `.mgMusic`)

> **Status:** decoded · **Code:** `src/engines/surfacethunder/formats/sound.cpp` · **Checked on:** the English 1.0 release: `Sounds.mgf`'s 84 `.mgSnd` and `MUSIC.MGF`'s 12 `.mgMusic`, every header read · **Confidence:** confirmed unless marked

## Overview

The sound effects are 84 `.mgSnd` files in `Sounds.mgf`, and the music
12 `.mgMusic` pieces in the CD's `MUSIC.MGF` ([mgf.md](mgf.md)), named
by when they play: `InGame%d`, `Menu%d`, `Credits%d`, `Boss%d`,
`WinCampaign%d`, `Failure%d` and `Success%d` (0x47c204 to 0x47c278).
Both kinds are plain PCM after the same 40-byte header: no compression.

## Layout

All numbers little-endian.

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | 16 in every file |
| 0x04 | 4 | 0xfa0101ce, the mark the program checks (0x4539c2) |
| 0x08 | 4 | 0 in every file |
| 0x0c | 4 | How many bytes of samples follow the header: the file's size less 40 |
| 0x10 | 4 | Samples a second: 22050 in most; 8000, 11025 and 44100 in a few |
| 0x14 | 4 | Channels: 1, or 2 in the music and one sound |
| 0x18 | 4 | Bits a sample: 16, or 8 in two sounds (`GunBig`, `Seagull2`) |
| 0x1c | 4 | 0 in every file; with 0x20, a part to play again *(guessed)* |
| 0x20 | 4 | 0 in every file |
| 0x24 | 4 | 0 in every file |
| 0x28 | | The samples, the channels' interleaved |

16-bit samples are signed; 8-bit ones are unsigned, around 0x80, as in
a WAV file: both 8-bit sounds centre there.

## Behaviour

The program reads the 40 bytes and refuses a file without the mark
(0x4539a0). It keeps the rate, channels and bits, and the words at
0x1c, 0x20 and 0x24; when 0x1c and 0x20 are both set it marks the
sound with a flag (0x200) of its own, which is why they're taken to
be a part to play again. No file sets them.

## In Reluva

`parseSound` (`src/engines/surfacethunder/formats/sound.h`) reads either
kind into 16-bit samples. The data viewer's *Sounds* and *Music* pages
show each one's waveform and play it.

```bash
reluva-tool surfacethunder page <install> sounds <out.png>
```

## Sources and checks

- **Where the facts come from:** the 96 files' headers compared; the
  program's loader at 0x4539a0.
- **How it was checked:** every header read as above, each data size
  matching the file's; sounds and music of each kind drawn by the
  viewer's pages and their waveforms looked at; the unit test `surfacethunder.unit.sound`.

## Open questions

- What 0x00, 0x08, 0x1c, 0x20 and 0x24 are; no file sets the last four.
