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
| 0x00 | 4 | 16 in every file; the program never reads it |
| 0x04 | 4 | 0xfa0101ce, the mark the program checks (0x4539c2) |
| 0x08 | 4 | The sound's number, by which the program finds it once loaded (0x4525bd): 0 in every file, and replaced by the number the code loading it gives, unless that is -1 (0x4524a0, 0x452a37) |
| 0x0c | 4 | How many bytes of samples follow the header: the file's size less 40 |
| 0x10 | 4 | Samples a second: 22050 in most; 8000, 11025 and 44100 in a few |
| 0x14 | 4 | Channels: 1, or 2 in the music and one sound |
| 0x18 | 4 | Bits a sample: 16, or 8 in two sounds (`GunBig`, `Seagull2`) |
| 0x1c | 4 | Where a loop starts, in bytes into the samples: 0 in every file |
| 0x20 | 4 | Where it ends, in bytes: 0 in every file |
| 0x24 | 4 | How many times the loop plays again, 999 for ever: 0 in every file |
| 0x28 | | The samples, the channels' interleaved |

16-bit samples are signed; 8-bit ones are unsigned, around 0x80, as in
a WAV file: both 8-bit sounds centre there.

## Behaviour

The program opens a sound at 0x4537b0, which tries it as a WAV file
first (0x453820) and as this format second (0x4539a0), so it would
play a plain WAV as well. This format's loader reads the 40 bytes and
refuses a file without the mark; it keeps the number, the size, the
rate, channels and bits, and the loop. Only when 0x1c and 0x20 are
both set does it mark the sound as looping (flag 0x200, 0x453a1e), so
a loop can't start at byte 0. The WAV reader fills the same three from
a `smpl` chunk's first loop (0x4538ed to 0x45395b), which is what
fixes their meaning.

A looping sound plays from its start; when it reaches the loop's end,
a DirectSound notification (0x4521c0, 0x4522a1) has the sound thread
(0x453610) put it back to the loop's start (0x45367a), then counts
down (0x45368b); at 0 it lets the sound play on to its end (0x4536a8).
So the looped part plays again as many times as the count, 0 the same
as 1, and 999 is never counted down (0x453680). No file sets a loop.

## In Reluva

`parseSound` (`src/engines/surfacethunder/formats/sound.h`) reads either
kind into 16-bit samples. The data viewer's *Sounds* and *Music* pages
show each one's waveform and play it.

```bash
reluva-tool surfacethunder page <install> sounds <out.png>
```

## Sources and checks

- **Where the facts come from:** the 96 files' headers compared; the
  program's loader at 0x4539a0, its WAV reader and the code that plays
  a looping sound.
- **How it was checked:** every header read as above, each data size
  matching the file's; sounds and music of each kind drawn by the
  viewer's pages and their waveforms looked at; the unit test `surfacethunder.unit.sound`.

## Open questions

None open.
