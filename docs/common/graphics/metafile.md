# Windows metafiles (`.wmf`)

## What it is

Pictures kept as the GDI calls that draw them, used for clip art, help
files and scalable art in 16-bit programs. Played by
`src/image/metafile.cpp` (`image::drawMetafile`) onto an RGBA picture of
any size.

## What Reluva supports

- Files with and without a placeable header; `image::readMetafileInfo`
  gives their bounds.
- Windows (origin, size, scaling), saved contexts, clip rectangles.
- Lines, rectangles, rounded rectangles, ellipses, arcs, pies, chords,
  polygons, single pixels, by the [shared shapes](shapes.md).
- Pens; solid, hatched and bitmap brushes; the raster operations; colours
  through a palette.
- [Bitmaps](bitmaps.md) copied and stretched, mirrored too.
- Text, aligned, with its background, box and spacing, in
  [Windows' fonts](windows-fonts.md) given by the caller, matched by name
  and nearest height, or else in Reluva's built-in font, whose shapes
  aren't the original's.

Left out: regions, flood fills, bitmaps in a device's format or with
palette indices for colours, viewports, and turned text, which is drawn
level. `MetafileOptions::skipped` says which records of a file were.

## The format

A placeable file starts with 22 bytes: `0x9ac6cdd7`, a word, the bounds
(four signed words), units to the inch, 4 bytes, and a checksum, which
isn't tested. Then come an 18-byte header (type, header size in words,
version, file size, objects, largest record) and the records.

A record is its size in words (32 bits), its function, and the call's
parameters as 16-bit words, last first. Points in polygons and the data
after the parameters keep their order. The function's high byte is how many
parameters it has at least, but for `SelectPalette` (`0x0234`), which has
one. Function 0 ends the file.

Objects (pens, brushes, fonts, palettes) go into the first free place of a
table, and are chosen and deleted by their number there.

## How it works

The window, from the placeable bounds or the file's own records, always
fills the picture, whatever the mapping mode. `StretchDIBits` counts a
source's rows from the bitmap's bottom; `StretchBlt` counts from its top.

## Sources and checks

- **Confidence:** published: Microsoft's
  [[MS-WMF]](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-wmf/)
  and its GDI documentation.
- The built-in font's size next to the height asked for is a match by eye
  *(guessed)*.
- **Checked** by `common.unit.windows_formats` on metafiles built in the
  test, and with bytes changed at random under the sanitizers. No clip art
  made by another program has been compared.

## Used by

- [Help files](../winhelp.md)' pictures.
