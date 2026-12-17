# The OpenGL stand-in

## What it is

A clean-room OpenGL 1.1 context drawn in software, and the x86 binding
that serves it to Reluva's interpreter as `opengl32.dll` and `glu32.dll`.

- **The context:** `src/graphics/opengl/` holds it. `gl_defs.h` has
  OpenGL 1.1's tokens. `context.h` and `context.cpp` hold the state, the
  matrices, textures and pixel transfer. `raster.cpp` has the pipeline
  from a vertex to the window's buffers.
- **The buffers:** a `Framebuffer` holds a window's colour, front and
  back, and its depth, at the bits its pixel format gives.
- **The binding:** `OpenGLDll` (`src/emulation/x86/opengl/`) serves the
  exports.
- **The pixel formats:** GDI32's pixel-format functions, which on Windows
  carry a window's format over to OpenGL, are served by the binding too.

It was written for Streets of SimCity's OpenGL renderer, and serves the
calls that renderer makes. The state and the drawing behind those calls
follow the specification for every case, not only the ones the game
uses.

## What Reluva supports

- **The 35 functions of `opengl32.dll` that Streets of SimCity imports**,
  32 of OpenGL's and three of `wgl`'s, and GLU's `gluOrtho2D`, with GDI32's
  `ChoosePixelFormat`, `DescribePixelFormat`, `GetPixelFormat`,
  `SetPixelFormat` and `SwapBuffers`.
- **Behind them, as the OpenGL 1.1 specification gives it:**
  - **Vertices and matrices:** points, lines (with their width), every
    polygon primitive, the modelview, projection and texture matrices
    with their stacks, and clipping in clip coordinates.
  - **Rasterization:** culling, flat and smooth shading, and
    perspective-correct values.
  - **Textures:** 2D, with mipmaps, nearest and linear filters, repeat
    and clamp, the border colour, and the four texture environments.
    A texture that isn't complete is drawn as if texturing were off.
  - **Per fragment:** fog (linear, exp, exp2), the alpha and depth tests,
    and blending.
  - **Pixel transfer:** `glDrawPixels` from the raster position,
    unpacking (alignment, row length, skips, byte swapping), and colour
    indices through the pixel maps.
  - **The rest of the state:** `glPushAttrib` and `glPopAttrib` for the
    groups the state above belongs to, and the errors each call can set.
- **The buffers:** any of the formats a binding is given (by default one:
  5:6:5 colour, no alpha, 16-bit depth, double-buffered), stored at those
  bits.
- **Not supported:** lighting, stencil, scissor, line stipple and
  smoothing, 1D textures and `GL_BITMAP` pixels. Enabling one of them is
  accepted and logged once, and the drawing goes on as if it were off.
  Reading pixels back, textures' borders, dithering, display lists,
  vertex arrays and the functions no program has asked for are not
  carried out either.

### Extension points

- **Exports:** each is one line in `OpenGLDll::addAll()` over a
  `Context` method. A program that imports more of OpenGL 1.1 gets the
  calls it needs added there, with the state behind them in `Context`.
- **Pixel formats:** `OpenGLDll`'s constructor takes the list the program
  chooses from; a format with alpha or a deeper depth buffer is stored as
  its bits say.
- **The GPU:** the context draws on the processor. Its fragments go
  through one function, `Context::fragment()`, where a GPU backend
  would take over.

### Open questions

- None of the choices below has been checked against a period OpenGL
  driver, which may round, sample and rasterize lines differently.

## How it works

### The context and the window

`wglCreateContext` needs a device context whose window has a pixel
format. `SetPixelFormat` gives the window its buffers, once, sized to its
client area. `wglMakeCurrent` makes a context current on the calling
thread. The first time a context is made current, its viewport is set to
the window's size, as the specification says. Calls made on a thread
without a current context do nothing, as OpenGL's do. `SwapBuffers`
swaps the window's buffers and hands the front one to whoever shows it.

The device contexts are the emulator's own (`Win32Process::windowOfDc`),
so the window is found from the device context the program passes.

### From a vertex to a fragment

- **Transforming:** each vertex is taken through the modelview matrix to
  eye coordinates, then through the projection to clip coordinates. The
  current colour is clamped to 0 to 1 there, since there's no lighting.
- **Primitives:** they're assembled as `glBegin`'s mode gives them, and
  clipped against the six planes of the view volume. Values at new
  vertices are interpolated in clip coordinates.
- **Window coordinates:** clipped vertices are divided by w and taken
  through the viewport and depth range.
- **Polygons** are culled by their signed area, then drawn as a fan of
  triangles.
- **Flat shading** takes the colour of the last vertex of each triangle,
  or of a polygon's first, as the specification's table says.

### The rules Reluva chose

The specification allows a range of results in places. These are the
ones taken:

- **Polygons:** a pixel is drawn when its centre is inside. Positions are
  snapped to 1/256 of a pixel, as hardware's fixed point did, so that the
  edge functions come out exact. A centre on an edge is drawn by the
  triangle that goes up that edge, or leftwards along a flat one. Two
  triangles that share an edge then never both draw a pixel on it, nor
  both miss it.
- **Values over a polygon** (colour, texture coordinates, fog's
  distance) are perspective-correct: interpolated over w, then divided
  by 1/w's interpolation.
- **Lines** draw the pixels a diamond-exit rule gives, from the first end
  up to but not including the last. A wider line repeats each pixel
  across the line's minor axis.
- **The level of detail** for mipmaps comes from the texture
  coordinates' change over one pixel in x and in y: the larger of the
  two.
- **Fog's distance** is the eye coordinates' |z / w|, which the
  specification allows in place of the true distance.

### Textures and pixel transfer

- **Textures:** `glTexImage2D` takes widths and heights that are powers
  of two, up to 1024, and levels 0 to 10. Its pixels are unpacked as
  `glPixelStore` says, and converted to the texture's components. Colour
  indices go through the `GL_PIXEL_MAP_I_TO_*` maps.
- **Sampling** uses nearest or linear, with repeat or clamp. With clamp,
  linear filtering at the edge mixes in the border colour.
- **The texture environment:** modulate, decal, blend and replace each
  take the texture's components as the specification's table gives
  them.
- **`glDrawPixels`** writes a rectangle from the raster position. A
  pixel goes to the window position its centre falls on. Each pixel goes
  through the same fragment operations as a polygon's, with the raster
  position's colour and depth.
- **Reading guest memory:** where a program's pointer doesn't cover all
  the bytes a call reads, a texture is left undefined and a
  `glDrawPixels` isn't drawn. Each is logged once.

### Fragments

Each fragment goes through these steps, in this order:

1. pixel ownership: pixels outside the window are dropped;
2. texturing;
3. fog;
4. the alpha test;
5. the depth test;
6. blending;
7. the write to the back buffer, at the buffer's bits.

There's no dithering, which the specification allows.

### The x86 binding

- **Arguments:** each export is a native function that pops its own
  arguments, as `__stdcall` does, and reads what they point at from guest
  memory. `gluOrtho2D` takes its four doubles as eight dwords.
- **Signed colours:** `glColor3b` and `glColor4b` take signed bytes and
  map each to (2c + 1) / 255, so a byte of 0xff is −1/255 and clamps to 0.
- **Pixel formats:** `ChoosePixelFormat` scores the formats it has by
  double buffering first, then colour bits, then depth bits.
  `DescribePixelFormat` answers with a 40-byte `PIXELFORMATDESCRIPTOR`:
  drawn to a window, OpenGL, double-buffered, RGBA, with each
  component's bits and shift.
- **Counting calls:** the binding counts every call made to it
  (`OpenGLDll::calls()`), for a host's report.

## Sources and checks

The rules (CONTRIBUTING.md, and this work's own): the OpenGL 1.1
specification and the published Windows interface for the functions'
arguments and results, in Reluva's own words; reverse engineering of the
game for which calls are made and how. **No implementation source was
used**: not Mesa, Wine, MAME or any other OpenGL implementation or
wrapper.

- **Where the facts come from:**
  - **What OpenGL does:** *The OpenGL Graphics System: A Specification
    (Version 1.1)* (Segal and Akeley, Silicon Graphics, 1997). It gives
    the pipeline, the errors, the defaults, the push and pop groups, the
    texture environment's tables and the pixel transfer. Where it leaves
    a choice, the choice is given above.
  - **The Windows side:** Microsoft's published Win32 reference, for the
    arguments and results of `wgl` and GDI32's pixel-format functions and
    the `PIXELFORMATDESCRIPTOR`.
  - **Which calls, and how they're called:** the disassembly of Streets
    of SimCity's `Streets.exe`
    ([its OpenGL renderer](../../engines/sparkal/games/streets/systems/opengl.md)).
- **How it was checked:**
  - **The tests:** `common.unit.opengl` checks:
    - the buffers' bits and the front buffer shown top row first;
    - the fill rule on a shared edge, with additive blending;
    - the viewport's pixels;
    - perspective-correct values from the game's own way of passing w;
    - an indexed texture through the pixel maps, with the alpha test;
    - an incomplete texture drawn untextured;
    - modulate and replace;
    - fog (none at eye z 0, half at a linear fog's midpoint);
    - `glDrawPixels`' unpack alignment, a raster position outside the
      view, and too few bytes;
    - the attribute stack and its underflow, and the errors inside
      `glBegin`;
    - clipping at the near plane and the view's side;
    - a line's pixels, and a wider line's;
    - blending;
    - the x86 binding, from `ChoosePixelFormat` to `SwapBuffers`, with
      the signed colours and calls without a context.
  - **A game:** Streets of SimCity's drives were drawn and looked at,
    leaving the drive and coming back.
- **Confidence:** published unless marked (docs/DOCUMENTATION_STANDARD.md):
  written from the OpenGL 1.1 specification, as Sources above says.

## Used by

- **`sparkal`**: Streets of SimCity's OpenGL renderer, with
  `renderer=opengl`
  ([the game on the OpenGL stand-in](../../engines/sparkal/games/streets/systems/opengl.md)).
