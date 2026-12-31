# Windows bitmaps (`.bmp`, DIB)

## What it is

Windows' own picture format: a file, or the same without its first 14
bytes (a device-independent bitmap, DIB) inside resources, icons,
metafiles and AVI movies. Read by `src/image/bmp.cpp`
(`image::decodeBmp`, `image::decodeDib`).

## What Reluva supports

- `BITMAPINFOHEADER` and the longer headers after it, and the 12-byte
  `BITMAPCOREHEADER` of Windows 2 and OS/2 1.
- 1, 4 and 8 bits a pixel, kept as palette indices; 16, 24 and 32, given
  as RGBA.
- RLE4, RLE8 and bit fields; rows from the bottom up or the top down.

OS/2 2's headers, and JPEG or PNG data in a bitmap, aren't read. A
picture may be up to 8,192 pixels a side.

## The format

After `BM`, the file's size and two reserved words comes the offset of the
pixels (at 10), then the DIB: its header, its palette, its pixels.

| Header | Size | Width, height | Bits a pixel | Palette entries |
|---|---|---|---|---|
| `BITMAPCOREHEADER` | 12 | 16 bits each, at 4 and 6 | at 10 | blue, green, red; always all of them |
| `BITMAPINFOHEADER` | 40 | 32 bits each, at 4 and 8 | at 14 | blue, green, red, 0; as many as the count at 32 says, 0 for all |

The offset may leave unused bytes before the pixels, two in most of LEGO
Chess's bitmaps. `image::decode`, which reads bitmaps with `stb_image`,
closes such a gap first: `stb_image` skips it twice in one of 16 bits a
pixel or more, which shifts its colours.

Rows are padded to 4 bytes and stored from the bottom up, unless the
height is negative.

**RLE8 and RLE4** are pairs of bytes. A count above 0 repeats the second
byte: one colour in RLE8, two that alternate in RLE4, the high half first.
A count of 0 is an escape: 0 ends the line, 1 ends the bitmap, 2 moves
right and down by the next two bytes, and 3 or more is that many pixels as
they are, padded to 16 bits. Pixels skipped stay at colour 0.

## Sources and checks

- **Confidence:** published: Microsoft's
  [bitmap documentation](https://learn.microsoft.com/en-us/windows/win32/gdi/bitmap-storage),
  its page on [compression](https://learn.microsoft.com/en-us/windows/win32/gdi/bitmap-compression) included.
- **Checked** by `common.unit.image` on bitmaps built in the test, and on
  those with their bytes changed at random under the address and undefined
  behaviour sanitizers.

## Used by

- [Icons](icons.md) and [metafiles](metafile.md).
- `yahtzee` and `stgenerations` for the games' own bitmaps.
