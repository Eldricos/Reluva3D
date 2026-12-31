# Later SMUSH videos (`.snm`)

## What it is

LucasArts' SMUSH video of about 1998 on, with 16-bit pictures, after the
8-bit kind of [`.san` files](smush.md). Reluva decodes it as Rogue
Squadron 3D's front end has it, in `src/video/sanm.cpp`
(`reluva::sanm::Decoder`): eight short loops, 504 by 375 or 640 by 480,
15 pictures a second, without sound.

## What Reluva supports

- **Pictures:** codec `Bl16`, in the four modes the files use: raw,
  blocks, and either kept picture again. Output is RGBA.
- **Not handled:** the codec's five other modes, which no file has; sound,
  which these files don't; other games' files, which nobody has tried.

## The format

Chunks: a tag (4 bytes), a size (4 bytes, big-endian, the header left out)
and that many bytes, padded to an even length. Inside, numbers are
little-endian. The file is one `SANM` chunk, holding:

| Chunk | What it holds |
|---|---|
| `SHDR` | The header, below |
| `FLHD` | What the frames are made of: a `Bl16` chunk of their size. Not needed |
| `ANNO` | A note by the tool, in some. Not needed |
| `FRME` | A frame: one or more `Bl16` pictures, the last of which is shown |

| `SHDR` offset | Size | Field |
|---|---|---|
| 2 | 2 | Frames |
| 8 | 2 | Width |
| 10 | 2 | Height |
| 14 | 4 | Microseconds a frame: 66667 |

### A `Bl16` picture

Pixels are 16 bits: 5 of red, 6 of green, 5 of blue. The decoder has three
pictures of the size with its height rounded up to 8: the one being made,
the last, and an older one (`0x52d756`).

| Offset | Size | Field |
|---|---|---|
| 8 | 4 | Width |
| 12 | 4 | Height |
| 16 | 2 | Its number in the sequence |
| 18 | 1 | Mode |
| 19 | 1 | What changes places after it |
| 24 | 8 | Four colours |
| 32 | 4 | The colour, in its first 2 bytes, both kept pictures are filled with at number 0 |
| 36 | 4 | The data's size |
| 40 | 512 | 256 colours |
| 560 | | The data |

| Mode | The picture |
|---|---|
| 0 | Its pixels as they are |
| 2 | Blocks, below; only if its number follows the last one's |
| 3 | The last picture again |
| 4 | The older one again |
| 1, 5, 6, 7, 8 | Half size; 16-bit runs; palette; half size of a palette; runs of a palette. In no file |

After it, if its number follows the last: with 1 at offset 19, it becomes
the last picture; with 2, it does and what was the last becomes the older;
with 0, neither changes.

**Blocks** are 8 by 8 pixels, by rows, each starting with a byte
(`0x52e40e`):

| Byte | The block |
|---|---|
| 0 to `0xF4` | The last picture's, moved by that entry of a table |
| `0xF5` | The last picture's, moved by the next 2 bytes, in pixels, signed |
| `0xF6` | The older picture's, in the same place |
| `0xF7` | A shape in two colours: its number, and two of the 256 |
| `0xF8` | The same, with two 2-byte colours |
| `0xF9` to `0xFC` | One of the four colours |
| `0xFD` | One of the 256: a byte |
| `0xFE` | A 2-byte colour |
| `0xFF` | Four quarters, each a block of half the side by the same table |

A block of 2 by 2 has its four pixels for `0xF7` (bytes, of the 256),
`0xF8` and `0xFF` (2 bytes each).

**The table of moves** is 255 pairs, across and down (`0x635530`; in the
code, `kMoves`).

**Shapes** are 256, for each size: a line from one of 16 points round the
block's edge to another, and all the pixels to one side of it. Which side
goes by the edges the two points are on (`0x52cd87`). The first colour is
the shape's, the second the rest's.

## Sources and checks

- **Where the facts come from:** the player in `Rogue Squadron.EXE`, read
  from its machine code (the addresses above), and the files' bytes.
- **How it was checked:** every picture of the eight files uses its data
  to its last byte, but for the padding and a spare line after the raw
  ones; the pictures were looked at. They haven't been compared with the
  game's own. `common.unit.video` decodes a file built in the test.
- **Confidence:** from the code.

## Used by

- **`factor5`**: Rogue Squadron 3D's front end
  ([its README](../../engines/factor5/games/rogue/README.md#its-files)).
