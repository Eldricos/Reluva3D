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
  had, on a machine said to have a Voodoo
  (`MediaLibraries::Machine::voodooOpenGl`): `3dfxgl.dll` is this library
  as [3dfx's MiniGL](#3dfxs-minigl) answers, and `3dfxvgl.dll` is this
  library under that name. They have all of OpenGL, more than the real ones
  did. Either stands in for a game's own copy of the same name; a game that
  brings another by its own name runs it, on whatever Glide its host gives
  it.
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

### 3dfx's MiniGL

What `3dfxgl.dll` gives that `opengl32.dll` doesn't, as the copy that
Quake II's demo came with ("3Dfx OpenGL 1.1 For Quake(TM)", built in
1997) does *(from the code)*. A context made by its `wglCreateContext`
answers as it, and its window's buffers are its own. Its own functions
(the four pixel format calls, `wglCreateContext` and `wglGetProcAddress`)
take a native address only once a program imports them or asks
`GetProcAddress` for them, as the windows engine's loader finds them
(`Win32Process::provideWhenImported`), so a process that never uses it
spends none of its room for natives on them; the rest are
`opengl32.dll`'s own.

- **Its strings**: `3Dfx Interactive Inc.`, `3Dfx Interactive Voodoo(tm)`,
  `1.1`, and `3DFX_set_global_palette WGL_EXT_swap_control
  GL_EXT_paletted_texture GL_EXT_shared_texture_palette` (its glGetString,
  0x10003820).
- **Textures** up to 256 a side, the Voodoo's texture unit's largest, as
  `GL_MAX_TEXTURE_SIZE` says (its glGetIntegerv, 0x100036bd); a larger one
  is refused, and GLU's mipmaps start no larger.
- **Pixel formats** aren't its to choose: `wglDescribePixelFormat` describes
  none and `wglGetPixelFormat` says none, `wglChoosePixelFormat` gives 1
  whatever is asked, and `wglSetPixelFormat` takes 1 alone (0x100022e0,
  0x10002300, 0x10002d00, 0x10002d10).
- **`3DFX_set_global_palette`**, found by `wglGetProcAddress` under the
  extension's own name (0x10009fc0): a function of one pointer, to 256
  colours as 0x00RRGGBB, that it gives Glide's `grTexDownloadTable` as the
  palette (0x10009f80). Here they're the palette that textures of 8-bit
  indices share, as `glColorTableEXT` with `GL_SHARED_TEXTURE_PALETTE_EXT`
  makes it.
- **A Voodoo's 16 bits.** Its window draws into 5:6:5 colour buffers with
  16 bits of depth and no stencil, as a Voodoo's frame buffer is, and
  `glGet` says so; the stencil test passes, as there's no buffer for it. A
  game's `GL_DITHER`, on unless it turns it off, dithers what's drawn by
  the 4x4 ordered pattern of Direct3D's, where the player lets games dither
  (`DirectX::dither`, the same switch).
- **Shown on the screen**, as the board's own output: `SwapBuffers` and
  `glFlush`'s front buffer go to the whole screen
  (`DirectX::showScreen`), not the window, as a Voodoo Graphics or
  Voodoo2 shows its picture past the other card's. The frames are marked
  with their card's look (`DirectX::Frame::looked`). With the board's
  video filter on (`glide::Board::videoFilter`, the player's), they go
  through it first, the dither taken back out, as [the Voodoo's
  filter](../graphics/glide.md#video-filter) does; left to the game, it's
  off, as the MiniGL opens Glide by `grSstWinOpen`, which asks for no
  smoothing *(inferred)*.

Its own extensions' functions aren't the MiniGL's. Its `glColorTableEXT`
takes 256 colours of three bytes whatever the arguments say (0x1000a040);
this one's reads them as the arguments say. It draws through Glide, so its
blending and textures are the Voodoo's; this one draws through Direct3D's
pixel code at 8 bits a channel before the 16, so they're close, not the
same, unless the Voodoo's pipeline draws them, below.

#### Drawn by the Voodoo's pipeline

Off unless asked for (`MediaLibraries::Machine::voodooOpenGlPipeline`,
the windows engine's *MiniGL Drawing* setting): then the MiniGL's
triangles are drawn by the board's own pixel pipeline, [Glide's
core](../graphics/glide.md#the-pipeline-core), on the processor, so what it draws
is a Voodoo's pixels, its texture filtering, combine units, blending
and dither, not Direct3D's at 8 bits
(`src/emulation/x86/directx/glide_draws.cpp`). How the MiniGL itself turns
OpenGL's state into Glide's isn't traced; each piece here is the plain
one, from what the two APIs' documents say each setting does
*(inferred)*.

- **The buffers** stay the window's 5:6:5 and 16-bit depth surfaces. The
  pipeline's copies of them are taken when it first draws after another
  use, and put back before anything else reads, draws or shows them:
  `glReadPixels`, the depth and stencil calls, Direct3D's pixel code,
  `SwapBuffers` and `glFlush`, and the window changing size.
- **Corners**: Direct3D's pixel centres are on whole numbers, Glide's
  and OpenGL's at halves, so the context's screen places are moved back
  by half a pixel; depth is `z` times 65535, as the 16-bit depth buffer
  holds it; texture places times 256 along the texture's longer side
  and `1/w`, as Glide takes them.
- **Textures** go to the board's memory as they're first drawn with, in
  the formats closest to what the program asked for: 8-bit indices as
  Glide's `P8` with the palette they're drawn through, where it's
  opaque; RGB as 5:6:5, RGBA as 4:4:4:4 (5:5:5:1 where asked for),
  alpha, luminance and their pair as Glide's 8- and 16-bit ones, each
  channel's top bits *(guessed)*. When the memory is full, it's begun
  again. A texture larger than 256, or longer than 8 to 1 on a side, or
  not of powers of two, is left to Direct3D.
- **Combining**: one texture replacing, modulating, decaling or adding
  to the colour; two where the second modulates the first (Quake II's
  lightmaps), the second on the second texture unit, where the board
  has one. The depth test and mask, alpha test, blending (but the
  destination's alpha, which a 16-bit buffer hasn't), dither, the
  scissor box and the colour mask on or off are the Voodoo's own.
- **Fog** of a perspective view is the fog table's: each of its 64
  entries OpenGL's linear, exponential or squared exponential fog of
  that entry's w (Glide's `guFogTableIndexToW`).
- **Left to Direct3D's pixel code**, where the Voodoo has no way to do
  it: logic ops, stipples, stencils, a colour mask of some channels,
  fog by the vertex, other texture environments, more textures than the
  board has units, and separate specular colour where it's blended, its
  depth isn't written, or, fogged, it could saturate. Otherwise that
  colour is a second pass, added as Direct3D's specular highlights are
  ([directx.md](directx.md#a-voodoo-as-the-second-device)). What it
  draws goes on the same buffers, between the pipeline's.

*Tested* (`common.unit.opengl`, the MiniGL's cases): a shaded triangle
dithered, an 8-bit texture filtered through the shared palette and
modulated, in front by depth, a blend behind it, a logic op left to
Direct3D between them, and linear fog by the table, each the same pixel
for pixel as the pipeline gives for the same triangles drawn straight.
Quake II's test, with the setting, draws each of its frames this way,
none left to Direct3D *(seen, not traced)*.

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
- `3dfxgl.dll`'s answers are from the copy in Quake II's demo (126,464
  bytes, its version resource's "3Dfx OpenGL 1.1 For Quake(TM)"): its
  exports, strings, and the functions disassembled at the addresses given.
  `3dfxvgl.dll`'s name is from memory of the games that looked for it, and
  unconfirmed.
- `common.unit.opengl`'s *3dfx's MiniGL* calls `3dfxgl.dll`'s functions as
  a game does: its strings, limits and bit counts, its pixel format calls,
  a texture of 512 refused and GLU's of 600 made 256, the palette set and
  read back, a grey of 0.3 drawn as 5:6:5's nearest and shown on the
  screen marked looked, dithered by three values only where the game and
  the player both let it, and the dither through the board's filter
  brought back to within 2 levels of 0.3. Taking out the dither or the
  filter fails it. `opengl32.dll`'s context still answers as Reluva's.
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
- Quake II's test runs its OpenGL renderer on it, through `opengl32.dll`
  and through 3dfx's MiniGL, both at 640×480
  ([its page](../../engines/windows/games/quake2test/README.md)).
- **Confidence:** published unless marked.

## Used by

- Every program given [the media libraries](media-libraries.md).
- The MiniGL: the windows engine's games whose record has
  `kVoodooOpenGl` ([records](../../engines/windows/records.md#parts)).
