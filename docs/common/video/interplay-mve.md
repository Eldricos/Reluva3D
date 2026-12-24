# Interplay MVE films (`.mve`)

## What it is

The films of Interplay's games, and of some others that licensed it.
Reluva decodes them in `src/video/interplay_mve.cpp`
(`reluva::mve::Decoder`).

## What Reluva supports

- 8-bit pictures with a palette, of any size, in blocks of version 3.
- Sound of 16 bits, packed or not, and of 8 bits not packed; mono or
  stereo. Of a film with several languages, the first.

Films of 15-bit colour, packed 8-bit sound, and block coding 6 aren't
read: no game at hand has them. Unpacked sound, 8-bit sound and mono are
read as published, but only tried on what the tests make.

## The format

Little-endian. A header of 26 bytes: `Interplay MVE File`, 0x1a, 0; 26,
the header's size; 0x100, the version; and 0x1133, a check on it.

Then chunks: a size and a kind (a word each), then instructions. Each is a
size (a word), a type and a version (a byte each), and its data.

| Type | What it does | Data |
|---|---|---|
| 0, 1 | Ends the film, the chunk | |
| 2 | How long a frame is | microseconds (u32) times a word |
| 3 | The sound's form | a word; flags: 1 stereo, 2 16-bit, 4 packed (version 1); rate; the buffer's size |
| 4 | Starts or stops the sound | |
| 5 | The picture's size | across and down in blocks of 8; from version 1 how many buffers; from version 2 not 0 for 15-bit colour |
| 7 | Shows the picture | |
| 8, 9 | Sound, silence | a number; the languages it's for, a bit each; its bytes, unpacked; the data |
| 10 | The screen's mode | |
| 12 | Colours | the first, how many, then red, green and blue, 6 bits each |
| 13 | Colours, packed | for each 8 a byte of which follow, the first its lowest bit |
| 15 | The next picture's codings | 4 bits a block, the low half first |
| 17 | A picture | the header below, then the blocks' data |

19 and 21 are in every film seen; what they do isn't known, and nothing
is missed without them.

**A picture** starts with seven words: its number, the last one's, where it
goes (across and down), how much there is (across and down), all in blocks,
and flags, of which 1 swaps the two pictures kept first. So a picture is
drawn over the one before last.

**Blocks** are 8 by 8, left to right and top to bottom:

| Coding | The block |
|---|---|
| 0 | as in the last picture |
| 1 | left as it was |
| 2 | from this picture's buffer, right or down: a byte `b`; under 56, 8 + b % 7 across and b / 7 down; else (b - 56) % 29 - 14 across and 8 + (b - 56) / 29 down |
| 3 | the same, left and up |
| 4 | from the last picture, within 8: the low half less 8 across, the high half less 8 down |
| 5 | from the last picture: two signed bytes, across and down |
| 7 | 2 colours: a bit a pixel, or if the first colour is the larger, a bit for each 2 by 2 |
| 8 | 2 colours for each quarter (top left, bottom left, top right, bottom right); or if the first is the larger, for each half: left and right, or if the second pair's first is the larger, top and bottom |
| 9 | 4 colours, 2 bits each: for a pixel; or by which of the two pairs falls, for 2 by 2 (the second), 2 by 1 (the first) or 1 by 2 (both) |
| 10 | 4 colours for each quarter or half, as 8 |
| 11, 12, 13, 14 | a colour for each pixel, each 2 by 2, each 4 by 4, or for all of it |
| 15 | 2 colours in a chequerboard |

Bits are taken lowest first.

**Packed sound** is a 16-bit sample for each channel, then a byte for each
sample after them: which of 256 steps to add. The sum wraps at 16 bits.

## Sources and checks

- **Where the facts come from:** the published
  [description](https://wiki.multimedia.cx/index.php/Interplay_MVE), and
  Star Trek: Starfleet Academy's player (`sfa.exe` 1.00): the instructions
  (0x55f800), the pictures (0x560489), the sound (0x55faac, 0x55fadd) and
  its steps (0x5b64d0).
- **How it was checked:** 25 pictures of each of 60 of that game's films
  decoded here and by the program's own routine run alone in an emulator:
  every pixel the same. So was a made-up film of every coding, whose
  sum `common.unit.interplay` checks. All 556 films decode to their ends.
  The sound of 245 of the films was compared with
  [recordings](../../engines/stacademy/systems/missions.md#beside-a-recording)
  of the game: the same (correlation 0.98 for most, after the recordings' own
  compression), at the same speed over the longest tried, 106 seconds.
- **Confidence:** confirmed (the pictures and the sound),
  published (what that game's films don't have).

## Used by

- **`stacademy`**: its films, in the data viewer. The game plays them by
  its own program.
