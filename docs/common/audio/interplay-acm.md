# Interplay's ACM sounds (`.acm`)

## What it is

The packed sound of Interplay's games of the late 1990s, nothing to do
with Windows' Audio Compression Manager. Read by
`src/audio/interplay_acm.cpp` (`audio::decodeInterplayAcm`), and by
`audio::decodeSound`, which knows it by its start.

## What Reluva supports

Mono and stereo, any number of levels. A sound cut short goes on as if
zeros followed, up to its length, as the games' decoder does. Codings
numbered 1, 2, 25, 28, 30 and 31 aren't any, and are an error.

## The format

Little-endian, and a stream of bits after the header, each byte's lowest
first.

| Offset | Size | Field |
|---|---|---|
| 0 | 3 | 0x97 0x28 0x03 |
| 3 | 1 | 1, the version |
| 4 | 4 | Samples, every channel's together |
| 8 | 2 | Channels |
| 10 | 2 | Samples a second |
| 12 | 2 | Levels (the low 4 bits) and rows (the other 12) |

Then blocks, each of `rows` rows and 2^levels columns. A column is a band
of the sound's frequencies.

**A block** starts with 4 bits and a 16-bit step. Its values are all whole
multiples of the step, kept to 16 bits. (The 4 bits say how large a table
of multiples the original makes.) Then for each column, 5 bits number the
coding of its values, one for each row:

| Coding | Values | Bits |
|---|---|---|
| 0 | all 0 | none |
| 3 to 16 | -2^(n-1) and up | n, less 2^(n-1) |
| 17, 20, 23, 26 | to ±1, ±2, ±3, ±4 | `0` two zeros, `10` one, `11` and the value |
| 18, 21, 24, 27 | to ±1, ±2, ±3, ±4 | `0` a zero, `1` and the value |
| 19 | three to ±1 | 5: digits in base 3, the first lowest |
| 22 | three to ±2 | 7: digits in base 5 |
| 29 | two to ±5 | 7: digits in base 11 |

"The value" is 1 bit up to ±1, 2 up to ±2, 3 up to ±4, counting from the
lowest and leaving out 0. In 23 and 24 it is `0` and a bit for ±1, or `1`
and 2 bits for -3, -2, 2, 3. A packed code too large for its digits
stands for the lowest value each time. What's left over at the end of a
column is dropped.

**The bands are joined** in pairs, a level at a time, until one column is
left. For two bands side by side, with `l` and `h` the values of a row, and
`l'` and `h'` those of the row before, two samples come out: `l' + 2h' + l`
and `2l - h' - h`. Each level has the last row's values from where it left
off, the first level's kept to 16 bits. The rows are taken 2048 / columns -
2 at a time (at least one). After the first level 1 is added to the first
band's values, which rounds the result: the samples are what's left, shifted
right by the number of levels.

## Sources and checks

- **Where the facts come from:** the decoder in Star Trek: Starfleet
  Academy's `sfa.exe` 1.00: its header (0x559990), blocks (0x5592d0), the
  table of codings (0x5b57c8), and joining (0x5594e0).
- **How it was checked:** 265 of that game's sounds, voices and music,
  mono and stereo, decoded here and by the program's own routines run
  alone in an emulator: every sample the same. So were made-up sounds of
  every coding, whose sums `common.unit.interplay` checks.
- **Confidence:** confirmed.

## Used by

- **`stacademy`**: every sound but the films'
  ([sounds.md](../../engines/stacademy/formats/sounds.md)).
