# SANM videos (`.san`, `.znm`)

## What it is

LucasArts' SMUSH video of the late 1990s, in 16-bit colour: the format
that came after [the 8-bit SMUSH](smush.md). Reluva decodes it in
`src/video/sanm.cpp` (`reluva::sanm::Decoder`; `reluva::sanm::Bl16` for
the pictures alone), from Star Wars: Force Commander's `Smush.dll`
*(from the code)*, whose addresses these are, and the game's 18 files:
640 by 480, 15 frames a second, 22,050 Hz stereo.

## What Reluva supports

- **Files** as they are, or packed with gzip, as Force Commander's `.znm`
  are. A packed one is unpacked as it's played (`reluva::GzipReader`):
  the longest is 165 MB.
- **Pictures:** `Bl16`, all nine of its codecs. The game's files use 2, 3,
  4 and 5.
- **Sound:** `Wave` chunks of [VIMA](../audio/vima.md), mono or stereo.
- **Not handled:** a picture whose width isn't in whole blocks of 8, the
  smoothing the player can do afterwards, and going back or to a frame in
  the middle.

## The format

Chunks: a tag (4 bytes), a size (4 bytes, big-endian, the header left out)
and that many bytes, padded to an even length. Numbers inside are
little-endian unless said. The file is one `SANM` chunk: a `SHDR`, a
`FLHD`, in one file an `ANNO` (text), then a `FRME` for each frame.

### SHDR

1,062 bytes, of which these are used:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | 1 |
| 2 | 4 | Frames |
| 8 | 2 | Width |
| 10 | 2 | Height |
| 14 | 4 | Microseconds a frame: 66,667 |

### FLHD

Chunks again: `Bl16` (8 bytes, its width and height among them), and
`Wave` if there's sound: samples a second, channels, and a size, 4 bytes
each.

### A frame

A `Wave`, a `Bl16`, or both, the sound first; a frame without a picture
keeps the last. The first frame has 3⅓ seconds of sound, so the sound
stays that far ahead of the picture, and it ends a little after it. One of
the game's files has no sound.

`Wave` is a count of samples for each channel (4 bytes, big-endian), then
VIMA. A count of -1 is followed by a number and then the real count
(`0x1000af30`); the player starts its stream again when that number
changes.

### A picture

A header of 560 bytes, then what its codec has (`0x1000bfa0`):

| Offset | Size | Field |
|---|---|---|
| 8 | 4 | Width |
| 12 | 4 | Height |
| 16 | 2 | Its place in the sequence |
| 18 | 1 | Codec |
| 19 | 1 | What's kept of it: 0, 1 or 2 |
| 24 | 8 | Four colours, for codes `0xf9` to `0xfc` |
| 32 | 2 | What the buffers are filled with at the sequence's start |
| 36 | 4 | Codec 5's size unpacked |
| 40 | 512 | The book: 256 colours |

A colour is 2 bytes: red in the top 5 bits, green in 6, blue in 5. Three
buffers are kept: the picture being made, the last, and the one before it.
A picture whose place is 0 starts a sequence: it first fills the last and
the one before with the header's colour.

| Codec | The picture |
|---|---|
| 0 | Its colours, row by row |
| 1 | Colours of one half as wide and high, enlarged |
| 2 | Blocks, below; passed over, so the last one shown stays, if its place isn't the one after the last picture's |
| 3 | The last one |
| 4 | The one before it |
| 5 | As 0, packed as runs |
| 6 | As 0, each a byte for a colour in the book |
| 7 | As 1, each a byte for a colour in the book |
| 8 | As 6, packed as runs |

- **Runs** (`0x1000f0e0`): a byte whose top 7 bits are a count less 1. With
  its lowest bit set, the next byte that many times; else that many bytes
  as they are.
- **Enlarged** (`0x1000c5b0`): the pixels go to the odd rows and columns.
  Between two in a row is their average, channel by channel, rounded down;
  the even rows are then the averages of the rows above and below. The
  first column and row are as the second.
- **What's kept**, once it's made, and only if its place is the one after
  the last picture's (or it starts a sequence): with 1 it becomes the
  last; with 2, the last becomes the one before, and it the last; with 0
  nothing changes.

### Blocks

Blocks of 8 by 8, row by row, each a code and what it needs
(`0x1000c93c`):

| Code | The block |
|---|---|
| below `0xf5` | From the last picture, moved by the code's entry in a table |
| `0xf5` | From the last picture, moved by a number of pixels (2 bytes, signed) |
| `0xf6` | From the one before, unmoved |
| `0xf7` | Two colours: a shape (a byte), then a byte in the book for its inside and one for the rest |
| `0xf8` | The same, with the two colours themselves |
| `0xf9` to `0xfc` | One of the header's four colours |
| `0xfd` | A colour in the book |
| `0xfe` | A colour |
| `0xff` | Four quarters, row by row, each a block of its own |

Blocks of 4 by 4 are the same (`0x1000ccd4`). In one of 2 by 2
(`0x1000ce9c`), `0xf7` has four bytes in the book, and `0xf8` and `0xff`
four colours.

- **Moves** are counted in pixels, row after row, so one can run over a
  row's end into the next. The table (`0x1001f308`) is a pair, right and
  down, for each code: `kMoves` in the code.
- **Shapes** (`0x1000bac0`) are made from 16 points around the block's
  edge: 256 of them, for the line from one point (the shape's top 4 bits)
  to another (the bottom 4), with all of the block on one side of it. Which
  side goes by the edges the two are on: from left to right, or from the
  top to a side, what's above; from top to bottom, or on the right edge,
  what's to the right; from the bottom to anywhere but the top, what's
  below; from the left edge otherwise, what's to the left. Between two points
  inside the block it's the line alone. The points are in the code
  (`Shapes`).
- **A shape that fills its block** still has its first pixel in the other
  colour: the player's loops go round at least once.

## Sources and checks

- **Where the facts come from:** `Smush.dll` of Force Commander's US
  retail 1.0, read from its machine code. MultimediaWiki's page on SMUSH
  outlines the container.
- **How it was checked:** `Smush.dll`'s own decoder, run in an emulator on
  every frame of the 18 files, and Reluva's: the same pixels in all 16,023,
  and the same sound *(confirmed)*. The same for 120 made-up pictures, of
  every codec and every kind of block, some out of sequence. Frames looked
  at in pictures. `common.unit.sanm` decodes movies built in the test, and
  damaged ones.
- **Confidence:** from the code unless marked.

## Used by

- **`gamepp`**: Force Commander's cut scenes, in the data viewer
  ([its page](../../engines/gamepp/systems/data-viewer.md)).

## Open questions

- The rest of `SHDR`, and the word at 552 of a picture's header (3).
- How the game shows a 16-bit colour on its screen: Reluva widens each
  channel by repeating its top bits.
