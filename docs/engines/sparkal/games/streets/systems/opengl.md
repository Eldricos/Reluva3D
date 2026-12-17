# Streets of SimCity: its OpenGL renderer on the OpenGL stand-in

> **Status:** partial · **Code:** `src/engines/sparkal/host/`, `src/emulation/x86/opengl/`, `src/graphics/opengl/` · **Checked against:** the disassembly of the English CD's `Streets.exe`, and the program run in Reluva's x86 emulator with `-o2` · **Confidence:** from the code unless marked

## Overview

The game has a third renderer beside its software and 3dfx ones: OpenGL
1.1, through `opengl32.dll` and `glu32.dll`. Like Glide, it draws only
the drives. The menus, the garage and the settings panel stay in
software, in DirectDraw. It's chosen on the command line with `-o2`.
In Reluva the launcher's Renderer setting chooses it
(`renderer=opengl`), and the game draws on Reluva's OpenGL stand-in
([common/graphics/opengl.md](../../../../../common/graphics/opengl.md)).

The renderer looks unfinished. Its fog is never set up, its text keeps
the font's black backgrounds, some of its line colours come out black,
and the dashboard's map screen shows no map. Each of these follows from
what the game asks of OpenGL, as the specification says OpenGL does it
(below). Reluva draws them as the game asks.

## How it works

### Choosing it

The command line's `-o` and a digit choose the renderer, read at
`0x470b46` through `0x470e60`:

- **0:** software;
- **1:** Glide;
- **2:** OpenGL.

Without `-o` the program looks for a 3dfx board and uses Glide if it
finds one (`0x4707c0`, `0x4705bd`), and software otherwise. It never
chooses OpenGL itself. The routine that sets the renderer up
(`0x53a580`) returns success for OpenGL without trying anything, so its
"Could not initialize OpenGL" message can't be shown.

### Opening and closing

When a drive starts, `0x53a730` does this:

1. **The screen:** DirectDraw's display mode is set to 640 by 480 in 16
   bits.
2. **The pixel format,** the first time only (`0x539c40`): `GetDC` on
   the game's window, then `ChoosePixelFormat` with a descriptor asking
   for double buffering, RGBA, 16 colour bits and 16 depth bits. Then
   `SetPixelFormat`, `GetPixelFormat` and `DescribePixelFormat`.
3. **The context:** `wglCreateContext` and `wglMakeCurrent`.
4. **The palette:** loaded into the four `GL_PIXEL_MAP_I_TO_*` maps, 256
   entries each. Alpha is 1 for every index but 0, whose alpha is 0. So
   index 0 is see-through under the alpha test.
5. **The textures:** uploaded.

Esc in a drive goes back to the 8-bit display mode, releases the context
(`wglMakeCurrent` with none) and deletes it. Continue makes a new one
and loads the maps again: two contexts made, one deleted, three
`wglMakeCurrent`s *(confirmed)*.

### A frame

Each frame starts at `0x53a910`:

- **The window:** `glViewport` of 640 by 480, and the colour buffer
  cleared.
- **What's off:** the depth test, dithering, blending, colour material
  and lighting are turned off, and fog is turned on.
- **The tests:** `glBlendFunc(GL_SRC_ALPHA, GL_ZERO)` and
  `glAlphaFunc(GL_GREATER, 0)` are set.
- **The matrices:** both are set to the identity. Then `gluOrtho2D` is
  applied to the modelview matrix, so vertices are given in screen
  pixels.
- **Textures:** the texture environment is set to `GL_REPLACE`. The
  texture bound at that moment is set to linear filters and repeat.

The game then draws in painter's order, far to near. The depth test is
never on. What it draws:

- **Faces:** textured triangle fans (`0x4abc00`). Each vertex is
  `glVertex4f(x·w, y·w, 0, w)`: x and y in screen pixels, multiplied by
  w for perspective-correct texturing, with z always 0.
- **Lines:** with `glColor3b` from the palette's bytes (`0x4aca0c`).
- **Text:** quads from the font's texture (`0x4ae700`). The texture is
  256 by 256, from the program's resource 0x80, with 16-pixel cells and
  9 pixels from one letter to the next. The alpha test is on, and a
  colour is set with `glColor4b`.
- **The dashboard's map:** uploaded into texture 0 each time it changes,
  128 by 128 (`0x4ae7f0`).
- **The dashboard and the car's roof:** pictures in colour indices
  (`0x51aa51`). The texture is turned off and the alpha test on inside
  `glPushAttrib(GL_ENABLE_BIT)`, then `glRasterPos2i` and
  `glDrawPixels`. The game sets the pack alignment, which only reading
  pixels uses, not the unpack one. Its pictures' widths are all
  multiples of 4, so the default unpack alignment of 4 reads them as
  meant.
- **Showing the frame** (`0x539f40`): `glFlush`, then `SwapBuffers`.

Over an 80-second run, counted by the stand-in *(confirmed)*:

- **Frames:** 346, about 13 a second.
- **Primitives:** about 1.7 million `glVertex4f`s in 497,477
  `glBegin`/`glEnd` pairs.
- **The 2D pictures:** 2,520 `glDrawPixels`.
- **Textures:** 1,539 `glTexImage2D`s.

### What the game's calls draw

Five things in the game's OpenGL frames differ from its Glide ones. Each
follows from the game's calls, as the specification says OpenGL takes
them:

- **No fog.** The routine that sets fog's mode and range (`0x4add30`)
  does it only when a context exists, and it's called before there is
  one. So fog keeps OpenGL's defaults: exponential, density 1. Its
  distance is measured from the eye, and every vertex has z 0, so no
  fog is drawn. The fog's colour is set each frame (`0x4adbe0`) but
  never seen.
- **The text's black backgrounds.** The font's cells are black around
  their letters, in colour indices other than 0, so only index 0's
  pixels are dropped by the alpha test. Under `GL_REPLACE` the text's
  `glColor4b` is ignored, so the letters keep the font's own white, as
  the texture's indices show *(confirmed)*.
- **Some lines black.** `glColor3b` takes signed bytes. The game passes
  palette bytes, so a component above 127 is negative, and OpenGL
  clamps it to 0.
- **The map screen shows no map.** Texture 0 is uploaded with one level
  and is never given a filter. The frame's linear filters go to the
  texture bound when the frame starts, and that's another one. So
  texture 0 keeps OpenGL's default minification filter, which wants
  mipmaps. With one level it isn't complete, and is drawn as if
  untextured *(inferred)*. Where the dashboard's `glDrawPixels` would
  cover the screen, its pixels are index 0, see-through, as its indices
  show *(confirmed)*.
- **Faces unshaded.** `GL_REPLACE` takes the texture's colour alone, so
  the faces aren't darkened as the Glide renderer's are *(seen, not
  traced)*.

## In Reluva

- **`sparkal::GameProcess`** (`host/game_process.h`, `.cpp`): with
  `Renderer::kOpenGl`, the command line starts with `-o2`. A
  `gl::OpenGLDll` serves `opengl32.dll`, `glu32.dll` and GDI32's pixel
  formats, with one format: 5:6:5 colour and 16-bit depth,
  double-buffered, what the game asks for.
- **`sparkal::Player`** (`host/player.h`, `.cpp`): each `SwapBuffers`
  shows the window's front buffer. DirectDraw's frames are left out
  while a context is current.
- **The launcher's Renderer setting** (`renderer`: `software`, `3dfx`
  or `opengl`), read by `SparkalEngine::run()`.
- **`reluva-tool sparkal host -opengl`:** the same. `-shots` writes each
  `-every` OpenGL frame as `opengl_NNNNN.png` too. The run ends by
  counting each OpenGL function called.
- **The speed:** about 13 frames a second in a drive, on the machine it
  was tried on. The stand-in draws on the processor.
- **Drawn as the game asks:** the five things above are drawn as
  OpenGL takes the game's calls, not as the Glide renderer draws
  ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)).

## Sources and checks

- **Where the facts come from:**
  - **The calls:** the disassembly of `Streets.exe`, at the addresses
    above.
  - **What OpenGL does with them:** the OpenGL 1.1 specification
    ([common/graphics/opengl.md](../../../../../common/graphics/opengl.md#sources-and-checks)).
  - **Runs:** `reluva-tool sparkal host -opengl` through Player's Choice
    into a drive, its OpenGL calls counted and its frames written.
- **How it was checked:**
  - **The frames:** a drive's frames were looked at against the Glide
    renderer's: the city, the cars, the rear-view mirror and the
    dashboard drawn, and the five differences above seen.
  - **The font and the dashboard:** the font's texture and the
    dashboard's indices were dumped, to see where the black backgrounds
    and the see-through map screen come from.
  - **Leaving and coming back:** Esc and Continue in a drive: the
    context deleted and a new one made.
  - **Tests:** `common.unit.opengl` checks the stand-in;
    `sparkal.unit.host` the renderer's set-up; and the game-files
    test's `opengl` step a drive with it, by the files opened and the
    functions called ([TESTING.md](../TESTING.md#the-game-files-test)).

## Open questions

- How the game's OpenGL frames looked on a period card's driver, which
  may have drawn some of the five differently.
- Whether the renderer was finished. The readme's command line section
  gives only `-o0`, and the game never chooses OpenGL itself.
