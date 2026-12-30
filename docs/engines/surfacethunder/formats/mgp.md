# Battleship: Surface Thunder: pictures (`.mgp`) and their compression

> **Status:** decoded · **Code:** `src/engines/surfacethunder/formats/picture.cpp` · **Checked on:** the English 1.0 release: `Pics.mgf`'s 7 `.mgp`, `Maps.mgf`'s 2 `.m2d` and the 744 textures in `Objects.mgf`'s models, every one read to its last byte and the pictures looked at · **Confidence:** from the code unless marked

## Overview

`Pics.mgf` ([mgf.md](mgf.md)) holds the menus' backgrounds as `.mgp`
pictures: `SunsetBackground`, `WaterBackground` and
`CreditsBackground`, 640 × 480, and four pictures of water at 320 × 240
to 640 × 480 (`w%dx%d.mgp`, 0x480bec). Their pixels are 16 bits,
RGB555, packed by the game's own compression, which the program calls
`lz77` and checks for at the start (0x44f434). The loader is at
0x44f3d0.

`Maps.mgf`'s two `.m2d` files are lists of the same records, small
swatches of the sea, sand and land, that the program never reads
*(inferred)*; see [the `.m2d` files](#the-m2d-files). The models' textures are 8-bit
records of the same kind, with a palette; see
[the models' textures](#the-models-textures).

## Layout

All numbers little-endian.

### The header

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | `lz77` |
| 0x04 | 4 | Width, in pixels |
| 0x08 | 4 | Height |
| 0x0c | 4 | Bytes a pixel: 2 in every `.mgp`, 1 in every texture |
| 0x10 | 4 | Bytes a row: the width times the bytes a pixel in every file |
| 0x14 | 4 | 0x7c1f, magenta, in every `.mgp`, 0 in every texture; the program never reads it (below) |
| 0x18 | 4 | Flags (below) |
| 0x1c | 36 | 0 |

The flags the loader looks at:

| Bit | What |
|---|---|
| 0x1 | The rows are stored as they are, not compressed (0x44f5da); no file has it |
| 0x4 | In every file; not looked at by the loader |
| 0x8 | A palette follows the header, in 0x408 bytes (0x44f4b4, 0x44f80d), unless 0x800000 is set too (0x44f7ff): every texture, no `.mgp` |
| 0x20000 | An alpha plane follows the pixels (0x44f6c7): only `CreditsBackground`, whose alpha is 255 throughout |

### The pixels

From 0x40, the rows top first, each as many bytes as the header says,
compressed as one stream ([below](#the-compression)). A pixel is RGB555:
red in bits 10 to 14, green 5 to 9, blue 0 to 4. With flag 0x20000 an
alpha plane follows, a byte a pixel, w × h, compressed as a stream of
its own: the loader reads it with the ring cleared again (0x44f709).

### The compression

The program reads the stream through 0x451570, which hands out bytes
from a ring of 16 KB (at 0x5018a8); when the ring has none left to hand
out it decodes one more block into it at the place it reads from next
(0x4513a0). A block's first byte says what it is by its top two bits:

| Bits | Block | What follows | Writes |
|---|---|---|---|
| `00` | A copy | 1 byte: with the first's low 6 bits, 14 bits of where in the ring; 1 byte of how many | That many bytes from that place in the ring, one by one |
| `01` | A short run | 1 byte | The first's low 6 bits of that byte |
| `10` | A long run | 1 byte, with the first's low 6 bits a 14-bit count; 1 byte | That many of that byte |
| `11` | Literals | The first's low 6 bits of bytes | Those bytes |

A copy is from a place in the ring, not a distance back. The ring is
the program's own buffer, 0x4000 bytes with 0x100 more after it: what's
written to the ring's first 256 bytes is copied after its end too, and
what a block writes past its end is copied back to its start (0x451320).
So a copy reaching past the ring's end reads the start's bytes as they
were when last mirrored. Both streams start with the ring cleared and
its place at 0.

### What's left out

The program never reads the colour word at 0x14: its loaders read the
header's other words (0x44f3d0, 0x44f790) and keep none of it. After
decompressing a 2-byte picture it turns each pixel of 0x8000 into
magenta, 0x7c1f (0x443253), and the surfaces it draws from leave
magenta out, which it sets for each itself (0x441d40; 0xf81f in 565,
0x441d2c). So 0x8000 is what a file marks a pixel to leave out with,
the `.m2d` records' colour word is 0x8000, and the header's word may
be what the tool took for the colour *(inferred)*. No `.mgp` has a
pixel of 0x8000 or 0x7c1f, so nothing in them is left out.

### The models' textures

Each textured material of a model ([npf.md](npf.md)) is followed by one
of these records, read by 0x44f790: 1 byte a pixel, flags 0x1c or
0x301c, 16 × 16 to 512 × 512. The palette after the header is 0x408
bytes whatever it uses of them; it's laid out as the sprites' is
([mgs.md](mgs.md#the-palette)): kind 2, three bytes an entry, the
number of entries and the first one's index, which the program sizes at
0x44bd90. The pixels follow, compressed the same way, each an index
into it. What the flags 0x1000 and 0x2000 say isn't known.

### The `.m2d` files

`Equator3.m2d` and `Equator45.m2d`, which are byte for byte the same, are
a 4-byte count (103) and then that many of the records above, one after
another, each 8 × 4 with flags 0x3414, a colour word of 0x8000 and no
alpha plane.

As RGB555, as the `.mgp` pictures are, they are swatches of terrain:
deep blue, lighter blue and cyan water, pale sand, dark green land, and
records that mix two or three of these in patterns of single pixels,
the colours a top-down map of a coast would be drawn in *(inferred)*.
Their 96 values are all of that kind, none bright or grey. There are 103
of them, not the 45 kinds of tile in the `.geo` grids ([geo.md](geo.md)),
and the `.mgTile` files' bytes aren't indices into them: 41% are 103 or
more ([mgtile.md](mgtile.md)).

The program doesn't read them *(inferred)*:

- It finds a file by its ending (0x451b40), which names the archive
  registered for it (0x451690), and then by its whole name in that
  archive (0x451be0). `.m2d` is among `Maps.mgf`'s endings (0x439780),
  and nothing else in the program names it: the string's only
  reference is that list.
- No file of the game, in the archives, the install or the CD, names an
  `.m2d`; the only names are in `Maps.mgf`'s own directory.
- The Classic boards' name, `equator45` (0x480cb0), is made into `.geo`
  and `.mgTileS` names (0x43f900), never an `.m2d` one.

In the game-files test's `classic`, `software` and `arcade` steps,
run with the run command's `-lookups`, which prints each name the
program asks its archives for, the program never asked for an `.m2d`.

## In Reluva

`parsePicture` (`src/engines/surfacethunder/formats/picture.h`) reads a
picture, the next of an `.m2d`'s or a model's texture, and
`pictureToImage` gives its colours as RGBA, by its palette at a byte a
pixel; `parsePictureList` reads an `.m2d`. The data viewer's *Pictures*
page shows each `.mgp`, and each `.m2d` as a sheet of its records, 13 to
a row; the *Models* page shows the textures on their models.

```bash
reluva-tool surfacethunder page <install> pictures <out.png>
reluva-tool surfacethunder decode <install>
```

## Sources and checks

- **Where the facts come from:** the program's loaders at 0x44f3d0 and,
  for the textures, 0x44f790, and its decompressor at 0x4513a0, 0x451570 and 0x451320; the files'
  headers compared; for the `.m2d` files, the program's archive lookup
  (0x451b40, 0x451be0) and a search of the program and the game's
  files for the ending.
- **How it was checked:** every `.mgp`, `.m2d` and texture read to its
  last byte,
  with nothing left over; the pictures drawn by the viewer and looked
  at, the backgrounds as the menus show them; the game-files test's
  `readers` step; the unit test `surfacethunder.unit.picture`. The
  `.m2d` records drawn as RGB555 and looked at.
- **The textures:** drawn on their models by the viewer and looked at:
  each sits where it belongs on its model, its colours plausible. They
  weren't compared with the game's own drawing.

## Open questions

- What the `.m2d` swatches were made for: a tool's, or a map the
  released game doesn't draw.
