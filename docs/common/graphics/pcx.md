# PC Paintbrush pictures (`.pcx`)

## What it is

ZSoft's picture format, which DOS and early Windows games used. Read by
`src/image/pcx.cpp` (`image::decodePcx`), and by `image::decode`, which
knows it by its start.

## What Reluva supports

Packed or not:

- 256 colours with a palette.
- 2, 4, 8 and 16 colours, as one to four planes of a bit each (EGA's).
- 4 colours of two bits in one plane (CGA's).
- 24 bits in three planes.

All but the last can give their palette indices too: a game may show a
picture in other colours than its own. Four bits a pixel in one plane, and
grey palettes, aren't read.

## The format

A header of 128 bytes, little-endian:

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | 10 |
| 1 | 1 | The version: 5 for 256 colours or more; 3 has no palette in the header |
| 2 | 1 | 1 if packed |
| 3 | 1 | Bits a pixel in each plane: 1, 2 or 8 |
| 4 | 8 | The first and last pixels: left, top, right, bottom |
| 16 | 48 | 16 colours, red, green and blue, 8 bits each; for CGA, below |
| 65 | 1 | Planes: 1; 3 for 24 bits; as many as bits a pixel for EGA's |
| 66 | 2 | Bytes a row in each plane |

The rows follow from the top, one plane after another in each, the
leftmost pixel in a byte's highest bits, and the first plane an index's
lowest bit. A byte of 0xc0 or more is a count (its low 6 bits) for the byte
after it; any other is itself. For 256 colours the file's last 769 bytes
are 12 and the palette, red, green and blue, 8 bits each.

A CGA picture's palette is two bytes: the high 4 bits of the one at 16 are
the background, one of EGA's 16 colours; in the one at 19, bit 6 is set for
cyan, magenta and white and clear for green, red and brown, and bit 5 is
set for their bright kinds. One plane of one bit is black and white. A
picture of version 3 is in EGA's 16 colours (`kEgaColors`,
`src/graphics/palette.h`).

## Sources and checks

- **Where the facts come from:** ZSoft's own published description, widely
  reprinted.
- **How it was checked:** `common.unit.image`; every one of Paganitzu's
  144 pictures, for EGA and CGA, read to its last row; and two of them
  laid over the original's screens in DOSBox, the same but where its text
  is.
- **Confidence:** published; confirmed for EGA's 16 colours and CGA's 4.

## Used by

- **`paganitzu`**: every picture in its picture libraries.
