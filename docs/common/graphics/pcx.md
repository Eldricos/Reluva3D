# PC Paintbrush pictures (`.pcx`)

## What it is

ZSoft's picture format, which DOS and early Windows games used. Read by
`src/image/pcx.cpp` (`image::decodePcx`), and by `image::decode`, which
knows it by its start.

## What Reluva supports

256 colours with a palette, whose indices it can give too, and 24 bits in
three planes; packed or not. Pictures of 2, 4 and 16 colours aren't read.

## The format

A header of 128 bytes, little-endian:

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | 10 |
| 1 | 1 | The version, 5 for these |
| 2 | 1 | 1 if packed |
| 3 | 1 | Bits a pixel in each plane (8) |
| 4 | 8 | The first and last pixels: left, top, right, bottom |
| 65 | 1 | Planes: 1, or 3 for 24 bits |
| 66 | 2 | Bytes a row in each plane |

The rows follow from the top, one plane after another in each. A byte of
0xc0 or more is a count (its low 6 bits) for the byte after it; any other
is itself. For 256 colours the file's last 769 bytes are 12 and the
palette, red, green and blue, 8 bits each.

## Sources and checks

- **Where the facts come from:** ZSoft's own published description, widely
  reprinted.
- **How it was checked:** `common.unit.image`, and Starfleet Academy's
  1,881 pictures, each read to its end, some looked at.
- **Confidence:** published.

## Used by

- **`stacademy`**: every picture and texture
  ([lwo.md](../../engines/stacademy/formats/lwo.md)).
