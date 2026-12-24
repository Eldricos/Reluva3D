# OpenGL

## What it is

`src/emulation/x86/opengl/`: Windows' `opengl32.dll` and `glu32.dll`, for
programs run in the [x86 emulator](README.md), with the parts of GDI that give a window a
pixel format. Its pictures are drawn by [Direct3D's pixel
code](directx.md), in software or on the GPU, not by the computer's own
OpenGL.

## What Reluva supports

- **OpenGL 1.1**, all its functions: drawing between `glBegin` and `glEnd`,
  from arrays and from display lists; lighting, fog, texture coordinates
  made up; 1D and 2D textures and texture objects; every test, blend and
  logic operation; pixels drawn, copied, read and transferred; bitmaps;
  evaluators; selection and feedback; the accumulation buffer; the
  attribute stacks; what `glGet` answers.
- **Windows' side**: two pixel formats, with a back buffer and without (32
  bits of colour, 24 of depth, 8 of stencil, 64 of accumulation), contexts,
  one a thread, that can share lists and textures, `wglUseFontBitmaps`, and
  GDI's gamma ramp.
- **Extensions**: two texture units (`GL_ARB_multitexture`), the
  environments that add and combine, palettes of a texture's own and
  shared, S3TC compression, `GL_EXT_bgra`, `abgr` and `packed_pixels`,
  compiled vertex arrays, `draw_range_elements`, separate specular colour,
  edge clamping, stencil wrapping, `rescale_normal`, point parameters, and
  what 1.1 took in under its older names; `WGL_EXT_swap_control` and
  `WGL_EXT_extensions_string`.
- **GLU 1.2** (`glu32.dll`): its matrices, `gluScaleImage` and mipmaps,
  spheres, cylinders and disks, and the tessellator, by its new functions
  and version 1.1's.
- **The MiniGLs**, cut-down drivers that games came with or 3dfx's cards
  had: `3dfxgl.dll` and `3dfxvgl.dll` are this library under those names,
  on a machine said to have a Voodoo (`MediaLibraries::Machine::voodooOpenGl`).
  They have all of OpenGL, more than the real ones did. A game that brings
  another by its own name runs it, on whatever Glide its host gives it.
- **Not supported**: NURBS (no renderer for them can be made, and their
  functions do nothing); colour-index windows; smooth (antialiased) points,
  lines and polygons, which are drawn as plain ones; the alpha of the
  window's pixels, which reads as 1; texture borders, past which the edge's
  texels go on; `wglUseFontOutlines`; planes over and under the main one;
  drawing into bitmaps; stereo.
- `GL_SGIS_multitexture` isn't offered. Its published specification numbers
  the texture units from 0x83C7, and drivers of 1997 had it otherwise, by a
  draft there's no document of; a program that finds neither it nor ARB's
  draws in more passes.

## How it works

- **Commands.** Each function reads its arguments from the program and
  makes a command (`Op`) of 32-bit words, pixels included, as the
  program's unpacking says. A command goes to `Context::issue`, which adds
  it to the display list being made, does it, or both; a list is played by
  doing its commands again.
- **Vertices** are transformed and lit as they're given
  (`gl_vertices.cpp`), and put together at `glEnd` (`gl_draw.cpp`).
  `glDrawElements` transforms each vertex once, however often it's used.
- **Clipping** is Direct3D's: the clip coordinates' z is taken from
  -w..w to 0..w first. The program's own clip planes, kept in the eye's
  space, are brought there by the inverse of the projection.
- **Placing.** Surfaces have their rows from the top and Direct3D's pixel
  centres on whole numbers, so y is turned over and half a pixel taken off
  x and y.
- **Which side** a polygon shows is found from its clip coordinates, before
  it's clipped, so a corner behind the viewer doesn't matter.
- **Triangles wait** in the context while the state they go through stays
  the same, then go to the device as one draw (`dx::Device::submit`).
- **A texture's environment** becomes a texture stage. Two operations were
  added to Direct3D's for them, of three arguments: a blend by the third,
  and a sum with a product; with a constant and a scale for each stage.
- **The colour mask, logic operations and the polygon stipple** are the
  pixel code's too. The GPU does the mask; a draw with either of the others
  is drawn in software, in its turn.
- **Fog** in a perspective view goes by each pixel's distance ahead of the
  eye, else by each vertex's, as the specification allows both.
- **Lines** are drawn as the specification has wide ones: as many pixels up
  and down, or across, as they're wide. Points are squares.
- **Buffers.** A window's are Direct3D surfaces of its client area's size,
  made again when it's resized. `SwapBuffers` copies the back buffer to the
  window (`Win32Process::drawIntoWindow`); one drawn in at the front is
  shown at `glFlush` and `glFinish`.
- Threads can each have a context, but the emulator runs one at a time.
- The swap interval is kept and answered, and changes nothing: whoever
  shows the frames paces them.

Choices of Reluva's own, where the specification leaves one: a list may
call others 64 deep; the texture and projection stacks are 4 deep;
textures go up to 2048 pixels; an incomplete one is as if it weren't
there; a mip level is chosen for a whole triangle, the nearest; every
internal format is kept with 8 bits a channel, whatever was asked for.

### GLU

- Its matrices and shapes are sent to OpenGL as commands, so they go in
  display lists as they would.
- **A picture's size** is changed by averaging what each new pixel covers,
  or going between the nearest when it grows. A texture's mipmaps start at
  the nearest power of two, the larger if it's midway *(inferred)*.
- **The tessellator** (`polygon_regions.cpp`) lays the polygon on a plane,
  cuts its edges wherever they meet, keeps those with the inside, by the
  winding rule, on one side only, and follows them round. Holes are joined
  to the loop round them and ears cut off till nothing's left. It gives
  triangles alone, never strips or fans, and points at one place are the
  first of them, with no call to combine them. `GLU_TESS_TOLERANCE` is kept
  and not used.
- The words of its errors are Reluva's own.

## Sources and checks

- **Where the facts come from:** *The OpenGL Graphics System: A
  Specification (Version 1.1)*; the extensions' specifications and the
  numbers in Khronos's registry; Microsoft's documentation of `wgl` and
  GDI's functions; the functions' prototypes, structures and numbers in the
  Windows SDK's `gl.h`, `glu.h` and `wingdi.h`; for GLU, *The OpenGL
  Graphics System Utility Library (Version 1.3)* and Microsoft's
  documentation. No OpenGL or GLU library's code was read.
- The two MiniGLs' file names are from memory of the games that looked for
  them, and unconfirmed. That they need GDI's pixel format functions under
  `wgl` names, and nothing else, is *(inferred)*.
- `common.unit.opengl` draws pictures whose pixels the specification's
  equations give (places, lighting, each texture environment, pixels,
  evaluators, selection, feedback), and a lit, textured, fogged and blended
  scene four ways, from single vertices, a list, arrays and polygons,
  which have to come out the same. Those of places, lighting, textures and
  pixels are drawn on the GPU too, and the scene there may differ from
  software's by one step of a colour.
- `common.unit.glu` checks each matrix, a point to the window and back,
  pictures scaled, how much of the window each shape covers, lit and
  culled, and the tessellator's callbacks. 4,000 polygons of random
  contours, half of them on a coarse grid so that points and edges fall on
  one another, are cut up by four winding rules, and each of 40 places has
  to be in one triangle if it's inside and in none if not.
- No game that uses it has been tried.
- **Confidence:** published unless marked.

## Used by

- Every program given [the media libraries](media-libraries.md).
