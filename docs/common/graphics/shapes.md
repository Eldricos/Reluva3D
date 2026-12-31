# GDI's shapes

## What it is

The lines, polygons and curves Windows' GDI draws, worked out as rows of
pixels whatever they're drawn on: `src/graphics/shapes.cpp`
(`reluva::shapes`).

## What Reluva supports

- Outlines (`stroke`) with solid, dashed and dotted pens a pixel wide, and
  solid ones of any width with round ends.
- Filled polygons (`fill`), alternate or winding, several at once.
- The points of ellipses, arcs and rounded rectangles.
- The six hatched brushes, and the 256 ternary and 16 pen raster
  operations.

A `Region` gathers the pixels and gives each once, so that operations such
as XOR come out right where a shape crosses itself, and a figure's inside
can leave out its border.

## How it works

- A line leaves its last point out, as `LineTo` does.
- A polygon's left and top edges are inside it and its right and bottom
  ones outside. A figure's outline covers those, so a rectangle drawn
  without a pen is a pixel smaller each way, as Windows' documentation
  says it is.
- Curves are polygons of enough points to pass through each pixel.
- A pen operation is the ternary one with the pen as its pattern.

## Sources and checks

- **Confidence:** published for what each call and operation does:
  Microsoft's [GDI documentation](https://learn.microsoft.com/en-us/windows/win32/gdi/windows-gdi).
- The exact pixels of slanted lines, curves and wide pens, and the lengths
  of the dashes, are Reluva's own *(guessed)*: they haven't been compared
  with Windows.
- **Checked** by `common.unit.windows_formats`.

## Used by

- [Metafiles](metafile.md).
- [Hosted Windows programs](../x86/windows.md)' lines, shapes and brushes.
- [Windows' vector fonts](windows-fonts.md).
- [Windows for 16-bit programs](../x86/win16-windows.md)' lines, polygons
  and raster operations.
