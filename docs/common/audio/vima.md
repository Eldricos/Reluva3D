# VIMA sound

## What it is

LucasArts' own IMA ADPCM, whose codes grow longer as the sound gets
louder. It's in the music (`.IMC`) and movies (`.SNM`) of its games of
the late 1990s. Reluva decodes it in `src/audio/vima.cpp`
(`reluva::audio::decodeVima`), from the movie player of X-Wing Alliance,
`TGSMUSH.DLL` (`0x1000b260`); addresses are that file's.

## What Reluva supports

One or two channels. Output: 16-bit samples, interleaved.

## The format

A block stands alone: nothing carries over from the one before. How many
samples it holds is for the file around it to say.

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | The first channel's step index, 0 to 88. With a second channel, every bit of it inverted, so its top bit is set |
| 1 | 2 | The first channel's starting sample, signed, **big-endian** |
| 3 | 3 | The same for the second channel, if there is one, its index as it is |

Then one run of bits, from the top of each byte down: every code of the
first channel, and right after the last of them every code of the
second.

A code's length goes by the step index before it (`0x1001d3d4`):

| Step index | Bits |
|---|---|
| 0 to 44 | 4 |
| 45 to 58 | 5 |
| 59 to 73 | 6 |
| 74 to 88 | 7 |

Its top bit is the sign, and the rest the size.

- **Every size bit set:** the sample itself follows, 16 bits, signed.
- **Else** the sample moves by the sum of the step (IMA's table of 89)
  for the size's top bit, half of it for the next, and so on, each
  halving rounded down; and, unless the size is 0, by the step shifted
  down by one less than the code's length. It's held to 16 bits.

The step index then moves, after a whole sample too, and is held to 0 to
88: down by one for a size in the lower half, and up in the upper half
(`0x1001d230` to `0x1001d2a0`):

| Bits | The upper half's steps up, from the smallest size |
|---|---|
| 4 | 1, 2, 4, 6 |
| 5 | 1, 1, 1, 2, 2, 4, 5, 6 |
| 6 | 1 five times, 2 four times, 4 three times, 5 twice, 6 twice |
| 7 | 1 ten times, 2 eight times, 4 six times, 5 four times, 6 four times |

## Sources and checks

- **Where the facts come from:** the player's machine code.
  `XWINGALLIANCE.EXE` has the same decoder for its music (`0x57ea60`), and
  the same tables (`0x598a80`, `0x598b38`).
- **How it was checked:** the sound of the game's opening movies, as
  its own program plays it in the emulator, against Reluva's: the same
  samples at the volume the program sets, to the rounding *(confirmed)*.
  Every block of the game's 51 pieces of music and 24 movies decodes, and
  `common.unit.sanm` decodes blocks made in code.
- **Confidence:** from the code unless marked.

## Used by

- [SANM movies](../video/sanm.md).
- **`xwing`**: X-Wing Alliance's music and movies
  ([its README](../../engines/xwing/games/xwa/README.md#its-files)).
