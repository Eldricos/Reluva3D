# SANM videos (`.snm`)

## What it is

The later, 16-bit kind of LucasArts' SMUSH video, played by the games of
1997 to 2000. Reluva decodes it as X-Wing Alliance's movies have it, in
`src/video/sanm.cpp` (`reluva::sanm::Decoder`), from the game's own
player, `TGSMUSH.DLL`; addresses are that file's. The earlier, 8-bit kind
is [another format](smush.md).

The game has 24: 640 by 480, or 640 by 400, at 15 frames a second, with
22,050 Hz stereo sound.

## What Reluva supports

- **Pictures:** the codec `Bl16`, all nine kinds of picture. The surface
  is RGBA, each 5- or 6-bit colour widened by its own top bits. A picture
  smaller than the movie stands in the middle of it.
- **Sound:** [VIMA](../audio/vima.md), one or two channels.
  `takeAudio()` hands over what each frame carried.
- **Frames read from the file as they're needed:** the longest movie is
  139 MB.
- **Not handled:** subtitles, which the game keeps in a text file of its
  own; the other codecs of the format, which no file seen has.

## The format

Chunks: a tag (4 bytes), a size (4 bytes, big-endian, the header left
out) and that many bytes, padded to an even length. The file is one
`SANM` chunk: `SHDR`, `FLHD`, then a `FRME` for each frame. Numbers are
little-endian but where marked.

### SHDR

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | 1 |
| 2 | 4 | Frames |
| 6 | 2 | 0 |
| 8 | 2 | Width |
| 10 | 2 | Height |
| 12 | 2 | 3 in most files, 4 in some; not known |
| 14 | 4 | Microseconds to a frame: 66667 |
| 18 | 1048 | Not known; not used by Reluva |

### FLHD

Chunks saying what the frames hold. `Bl16`, one or more, 8 bytes: 0,
the width, the height and 3, as words. `Wave`, 8 or 12 bytes: the rate
and the channels, four bytes each, and in the longer ones a number not
known.

### A frame's sound

`Wave` (`0x1000af20`): how many samples each channel has, 4 bytes,
**big-endian**; then a VIMA block. A negative count is a mark: the real
one is 8 bytes on, before the block. The first frame carries a little
over three seconds, ahead of the picture.

### A frame's picture

`Bl16` (`0x1000bf90`): a header of `0x230` bytes, then the data.

| Offset | Size | Field |
|---|---|---|
| 0 | 8 | Not used by the player |
| 8 | 4 | Width |
| 12 | 4 | Height |
| 16 | 2 | The picture's number in its scene, from 0 |
| 18 | 1 | Kind, below |
| 19 | 1 | How the buffers turn afterwards, below |
| 20 | 4 | Not used by the player |
| 24 | 8 | The small palette: 4 colours |
| 32 | 2 | Background |
| 34 | 2 | Not used by the player |
| 36 | 4 | The data's size unpacked, for the kinds in runs |
| 40 | 512 | The codebook: 256 colours |
| 552 | 8 | 3, then not known |

Colours are 16 bits: 5 of red, at the top, 6 of green and 5 of blue.

There are three buffers: the picture being made, the last, and the one
before. Number 0 starts a scene: both older buffers are filled with the
background.

| Kind | Picture | In the files |
|---|---|---|
| 0 | Its colours | Yes |
| 1 | Half its width and height in colours, the pixels between averaged (`0x1000c5a0`) | No |
| 2 | Blocks | Most |
| 3 | The last picture again | Yes |
| 4 | The one before it | Yes |
| 5 | Its colours' bytes in runs (`0x1000f140`) | Yes |
| 6 | A codebook number for each pixel | No |
| 7 | As 1, by the codebook (`0x1000c6f0`) | No |
| 8 | As 6, in runs | No |

- **Runs:** a byte, half of it plus one the length; bit 0 set, that many
  of the next byte; clear, that many bytes as they are.
- **Afterwards**, if the number follows the last one's: with 1 at offset
  19, the picture made becomes the last, and its buffer the next to draw
  in; with 2, the last also becomes the one before; with 0, nothing.
- **Blocks need the pictures before them:** where the number doesn't
  follow the last one's, they aren't decoded.

### Blocks

The picture in 8x8 blocks, row by row, on buffers rounded up to whole
blocks. Each starts with a byte (`0x1000c92c`):

| Byte | Block |
|---|---|
| 0 to `0xf4` | Copied from the last picture, moved by the motion table's entry (`0x1001f308`: x and y, in pixels) |
| `0xf5` | The same, moved by a 16-bit offset in pixels, row after row |
| `0xf6` | Copied from the picture before the last, from the same place |
| `0xf7` | A glyph: its number, then two codebook numbers |
| `0xf8` | A glyph: its number, then two colours |
| `0xf9` to `0xfc` | One colour, of the small palette |
| `0xfd` | One colour, by its codebook number |
| `0xfe` | One colour |
| `0xff` | In quarters: top left, top right, bottom left, bottom right |

Quarters are 4x4 blocks coded the same way (`0x1000ccc4`), and theirs
2x2 (`0x1000ce8c`), where `0xf7` is four codebook numbers, and `0xf8` and
`0xff` are four colours.

**A copy can reach past the last row.** Four of the game's movies do it,
from the last blocks of a row at the bottom. The original reads what's
next in its memory; Reluva takes black, which differs in a few pixels
for a frame *(confirmed)*.

### Glyphs

A glyph is a shape in two colours: a line between two of 16 points, and
the side of it that's filled, in the first colour; the rest is in the
second (`0x1000bab0`). Its number is 16 times the first point's, plus the
second's.

| Points | 0 to 15, as x, y |
|---|---|
| 4x4 | 0,0 1,0 2,0 3,0 3,1 3,2 3,3 2,3 1,3 0,3 0,2 0,1 1,1 2,1 2,2 1,2 |
| 8x8 | 0,0 2,0 5,0 7,0 7,1 7,3 7,4 7,6 7,7 5,7 2,7 0,7 0,6 0,4 0,3 0,1 |

The line has as many steps as its longer side, each rounded to the
nearest pixel. A point is on the top edge, else the bottom, else the
left, else the right, else none; and from each pixel of the line the
fill runs to an edge by the first of these that holds:

| The points' edges | Filled towards |
|---|---|
| Left and right; or one on the top, the other not on the bottom | The top |
| One on the bottom, the other not on the top | The bottom |
| Top and bottom; or one on the right, the other not on the left | The right |
| One on the left, the other not on the right | The left |
| Neither on an edge | Nothing |

## Sources and checks

- **Where the facts come from:** the player's machine code.
- **How it was checked:** 47 screens of the game's opening movies, as its
  own program draws them in the emulator, against Reluva's: 46 are the
  same pixels in 16-bit colour, and the last differs in one, where a
  copy reaches past the last row *(confirmed)*. Its sound is
  [the same](../audio/vima.md#sources-and-checks). All 24 files decode to
  their ends, and `common.unit.sanm` decodes a movie made in code.
- **Confidence:** from the code unless marked. The kinds no file has are
  only from the code and tested on made-up pictures.

## Used by

- **`xwing`**: X-Wing Alliance's movies
  ([its README](../../engines/xwing/games/xwa/README.md#its-files)).

## Open questions

- `SHDR`'s word at 12 and what follows 18, and the third number of a
  `Wave` in `FLHD`.
