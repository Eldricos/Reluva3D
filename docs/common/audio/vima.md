# VIMA sound

## What it is

LucasArts' ADPCM of the late 1990s, with codes of 4 to 7 bits: the sound
of its later SMUSH videos ([sanm.md](../video/sanm.md)) and of its iMUSE
music ([imuse.md](imuse.md)). Reluva decodes it in `src/audio/vima.cpp`
(`reluva::audio::decodeVima`), from the machine code of Star Wars: Force
Commander's own players *(from the code)*. The addresses here are its
`Smush.dll`'s; its `focom.exe` has the same tables.

## What Reluva supports

A block of any length, mono or stereo. Output: 16-bit samples, added to
what's there, interleaved. A block doesn't say how many samples it has, so
the caller does.

## The format

Numbers are big-endian, and bits are read from the top of each byte.

- **A start for each channel** (`0x1000af30`): its step index (a byte)
  and a sample (2 bytes) to count from, which isn't itself played. With
  two channels, the first's index has all its bits inverted, so its top
  bit is set.
- **The codes** (`0x1000b270`): all of the first channel's, then all of
  the second's, with nothing between them.

A code's size goes by the step index: 4 bits for 0 to 44, 5 for 45 to 58,
6 for 59 to 73, 7 for 74 to 88 (`0x1001d3d4`). Its top bit is the sign,
the rest its value.

- **A value of all ones:** the next 16 bits are the sample itself.
- **Any other:** the value's top bit stands for the step, the next for
  half of it, and so on; unless the value is 0, half of what its lowest
  bit stands for is added. Each part is rounded down by itself. The sum is
  added to the last sample, or taken from it, and kept within 16 bits. The
  steps are the IMA's 89 (`src/audio/ima.h`).
- **Then the index changes**, for both kinds, and is kept within 0 and 88:
  by -1 for the lower half of the values, and by these for the upper half
  (`0x1001d230` to `0x1001d2df`):

| Bits | Changes |
|---|---|
| 4 | 1, 2, 4, 6 |
| 5 | 1, 1, 1, 2, 2, 4, 5, 6 |
| 6 | 1 five times, 2 four times, 4 three times, 5, 5, 6, 6 |
| 7 | 1 ten times, 2 eight times, 4 six times, 5 four times, 6 four times |

## Sources and checks

- **Where the facts come from:** Force Commander's `Smush.dll` and
  `focom.exe`, read from their machine code. MultimediaWiki's page on VIMA
  says what it is.
- **How it was checked:** `Smush.dll`'s own decoder, run in an emulator,
  and Reluva's gave the same samples for all 15,333 blocks of sound in the
  game's cut scenes *(confirmed)*. `common.unit.imuse` decodes codes of
  every size worked out by hand, and damaged blocks.
- **Confidence:** from the code unless marked.

## Used by

- [SANM videos](../video/sanm.md) and [iMUSE music](imuse.md), and so
  `gamepp`.

## Open questions

- `focom.exe` decodes a stereo block another way when its start is a
  certain one (indexes and samples no real one would have, and a mark
  after them; `0x6b3782`). None of the game's music does; Reluva decodes
  such a block as any other.
