# Windows icons and cursors (`.ico`, `.cur`)

## What it is

Small pictures with a mask, as files and as executables' resources. Read by
`src/image/icon.cpp`: `image::readIconFile` for files, `decodeIcon`,
`decodeCursorResource` and `readIconGroup` for resources.

## What Reluva supports

- Pictures of 1, 4, 8, 24 and 32 bits a pixel, and PNG ones, up to 256
  pixels a side.
- The mask, and a 32-bit icon's own transparency.
- A cursor's hotspot. `Icon::cursor` makes a mouse pointer of either kind.
- Pixels that invert what's under them. They're marked in `Icon::inverts`;
  the pointer Reluva draws can't invert, so there they come out black.

Animated cursors (`.ani`) aren't read.

## The format

**A file** starts with a word of 0, its type (1 icons, 2 cursors) and how
many there are, then 16 bytes for each: width, height and colours (a byte
each), a reserved byte, two words, and the picture's size and offset (32
bits each). In a cursor file the two words are the hotspot's x and y.

**The picture** is a [DIB](bitmaps.md) without a file header whose height
is doubled: its pixels are followed by a mask of 1 bit a pixel, its rows
padded to 4 bytes. Where the mask is 1 Windows XORs the picture onto the
screen, so black leaves it and white inverts it.

**In an executable** each picture is a resource of its own (type 3 icons,
type 1 cursors, a cursor's starting with its hotspot, two words). A group
resource (type 14 or 12) lists them as the file's header does, but in 14
bytes each, the last word the picture's resource number.

## Sources and checks

- **Confidence:** published: Microsoft's documentation of
  [resource file formats](https://learn.microsoft.com/en-us/windows/win32/menurc/resource-file-formats).
- 32-bit icons whose fourth bytes are all 0 are taken as having no
  transparency of their own *(inferred)*: they come from before Windows XP
  gave that byte its meaning.
- **Checked** by `common.unit.windows_formats` on files built in the test,
  whole and cut at every length, and with bytes changed at random under the
  sanitizers.

## Used by

- The launcher, for a game's icon, from its `.ico`, its 32-bit program or
  its [16-bit one](../ne.md).
- [Windows for 16-bit programs](../x86/win16-windows.md)' icons and
  cursors.
