# EGA pictures

## What it is

Pictures as the 16-colour modes of IBM's Enhanced Graphics Adapter (1984)
hold them, and as many DOS games' files do: each pixel's four bits in four
planes. Read by `src/graphics/ega.cpp`.

## What Reluva supports

- Putting planes together into pixels, one byte each, with more than four
  planes for pictures that have a mask.
- The 16 standard colours, and what a palette register's value looks like
  in the 200-line modes.

The 350-line modes' 64 colours, and the card itself (its latches, write
modes and scrolling), aren't here: an engine draws on a picture of its own.

## The format

**A plane** has a bit for each pixel, a byte's top bit the leftmost, rows
from the top. The planes follow each other: blue, green, red and bright, so
the first plane is bit 0 of the pixel.

**The 16 colours,** as red, green and blue from 0 to 255: a colour's bit
gives 170, the bright bit adds 85 to all three. Colour 6 is the exception,
brown (170, 85, 0) where that would give a dark yellow.

**A palette register's value** in the 200-line modes, where the monitor is
driven as a CGA one is: bits 0 to 2 are blue, green and red, bit 4 is
bright, and the other two do nothing. The standard palette is 0 to 7, then
18h to 1Fh.

## The pixels' shape

A mode of 320 by 200 filled a 4:3 monitor, so its pixels are 1.2 times as tall
as they are wide, and a picture made for it looks squat in square ones. An
engine says so with `System::setPixelHeight` before it asks for its picture;
where the mouse is stays in the picture's own pixels.

## Sources and checks

- **Confidence:** published, in IBM's Enhanced Graphics Adapter technical
  reference and many books since; the pictures of five games read so are
  right to the eye.
- **Checked** by `common.unit.ega`, on small planes and every register
  value a game is known to use; the pixels' shape by
  `common.unit.sdl_picture`.

## Used by

- [Commander Keen](../../engines/keen/README.md): every picture.
