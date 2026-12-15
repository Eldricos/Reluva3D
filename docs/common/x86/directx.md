# DirectDraw, Direct3D and DirectInput

## What it is

`src/emulation/x86/com.{h,cpp}` makes COM objects programs can call. Each
interface is a vtable of native functions in the program's memory,
dispatching to a C++ object. `directx/` has the objects, written from the
DirectX 7 documentation, DirectX 5's for its Direct3D (`d3d5.cpp`) and
DirectX 6's for its (`d3d6.cpp`). Interfaces, method orders and IIDs are
the SDK headers' (`directx/interfaces.cpp`).

## What Reluva supports

- **DirectDraw:**
  - one adapter with 3D, made by `DirectDrawCreate`, `DirectDrawCreateEx`
    or COM (`CoCreateInstance` of `CLSID_DirectDraw`, for any of its
    interfaces, then `Initialize`);
  - the modes `DirectX::modes` lists;
  - surfaces in the program's memory, as programs lock them and write to
    them; one `IDirectDraw4` or `IDirectDraw7` makes on memory the
    program gives it (`DDSD_LPSURFACE`, its rows a `lPitch` apart) stays
    on it, and the memory stays the program's when it's let go;
  - blits (stretching, colour keys, colour and depth fills) and flipping
    chains, whose buffers `GetAttachedSurface` finds and
    `EnumAttachedSurfaces` lists (with a `DDSURFACEDESC2` from the
    fourth and seventh surface interfaces, a `DDSURFACEDESC` from the
    older ones);
  - palettes and clippers;
  - a surface's device context (`GetDC`, `ReleaseDC`), for GDI's text
    and bitmaps ([windows.md](windows.md)): colours become the surface's
    pixels, a palettized surface's as its palette's nearest entry;
  - the display's gamma ramp (`IDirectDrawGammaControl`, from any
    surface).

  What reaches the primary surface becomes `DirectX::frame()`, handed to
  the engine, through the gamma ramp. With more than one primary, made
  by more than one DirectDraw object, the one shown is the latest still
  kept: a program that makes a second object to try a device on, then
  lets it go, still shows the first's. In a window, that's the window's
  client area. A program drawing its window through GDI instead
  (`Win32Process::windowDrawn`) has each blit's picture handed over the
  same way. A frame says where it is on the screen (`Frame::x`, `y`: the
  client area's corner in a window, 0, 0 full screen), so the engine
  can put the pointer where the player points on the picture. With `DirectX::presentLate` a flip hands over the frame
  before, once its draws are done, and the program goes on while this
  one's are drawn. So does a blt to the primary of a plain copy (the
  same format and size, no colour key) from a surface a device draws to:
  the copy is made by the draw threads, each row by the thread that
  draws it, after that frame's draws and before the next's, and the blt
  shows the frame before. LEGO Island's island frames are 40 to 54%
  quicker for it on four processors, the same pixels a frame later.
- **Direct3D 1 and 2** (DirectX 3 and 5), on the same DirectDraw object:
  `IDirect3D` and `IDirect3D2`, listing the same RGB emulation and HAL
  devices with DirectX 5's `D3DDEVICEDESC` (204 bytes), a description for
  hardware and one for software each. A software device's hardware
  description has only its size: a colour model of 0 is how programs tell
  the two kinds apart.
- **Direct3D 1's device** (`IDirect3DDevice`), as DirectX 3 and 5
  programs make it: asked of a 16- or 32-bit RGB surface by the device's
  IID (`QueryInterface`, COM's aggregation), one a surface. It draws
  through a Direct3D 7 device on the surface, so it draws as that does.
  - **Execute buffers** (`IDirect3DExecuteBuffer`) in the program's
    memory, their D3DEXECUTEDATA's vertices and instructions run by
    `Execute`: `PROCESSVERTICES` into a pool of 65,536 vertices
    (copied as `D3DTLVERTEX`; to be transformed as `D3DLVERTEX`; or
    transformed and lit as `D3DVERTEX`), `TRIANGLE`, `LINE`, `POINT`,
    `STATERENDER`, `STATETRANSFORM` and `STATELIGHT` (the material and
    ambient light), `MATRIXLOAD`, `MATRIXMULTIPLY`, `TEXTURELOAD`,
    `BRANCHFORWARD`, `SETSTATUS` and `EXIT`; `SPAN` isn't drawn.
  - **Render states** are Direct3D 7's but for those it replaced with
    texture stages: the texture handle, address, filters and border
    colour go to the first stage, and `TEXTUREMAPBLEND` to its
    operations as the DirectX 6 documentation maps the legacy blends
    (DECAL and COPY the texture, MODULATE its colour times the vertex's
    and its own alpha if it has one, DECALALPHA, MODULATEALPHA, ADD).
    With no texture the vertex's colour is drawn. Culling starts off, as
    Direct3D 1's did.
  - **Matrices** by handle (`CreateMatrix`, `SetMatrix`), **viewports**
    (`IDirect3DViewport` and `IDirect3DViewport2`: the area drawn to, and
    `Clear` to the background material's colour), **materials** by handle,
    and **lights** (kept, not lit with).
  - **Textures:** a texture surface's `IDirect3DTexture` and
    `IDirect3DTexture2` are its own: `GetHandle`, and `Load` copying
    another's pixels and palette.
- **Direct3D 7:** RGB emulation and HAL devices, vertex buffers and state
  blocks. The drawing is a software rasterizer (`directx/raster.cpp`),
  which Retained Mode's stand-in draws through too, its vertices the
  host's ([d3drm.md](d3drm.md#drawing)):
  - the fixed-function pipeline: transforms, lighting (a lit colour
    clamped to 0 to 1 at the vertex), materials and their vertex-colour
    sources, and texture coordinate generation and
    transforms;
  - clipping to the view volume, and culling by winding; a flat-shaded
    triangle keeps its first vertex's colour however clipping cuts it;
  - pixel centres at whole coordinates, with a top-left fill rule;
  - perspective-correct interpolation;
  - up to 8 texture stages with all the D3D7 operations from DISABLE to
    BLENDCURRENTALPHA, mip levels and bilinear filtering;
  - colour keys, the alpha test, vertex and table fog, all the blend
    factors, and the depth test into any Z format.
- **`IDirect3D2`'s own devices** (`directx/d3d5.cpp`): besides
  Direct3D 1 and 2's above, `FindDevice` (by GUID and by hardware) and
  `CreateDevice`. The device is the Direct3D 7 one, as
  `IDirect3DDevice2`: its methods of the same name and arguments as
  Direct3D 7's are those; `GetCaps`, `EnumTextureFormats` (each format in
  a `DDSURFACEDESC`) and `GetDirect3D` are DirectX 5's own.
- **Direct3D 6** (`directx/d3d6.cpp`), on the same DirectDraw object:
  `IDirect3D3`, listing and finding Direct3D 5's devices in DirectX 6's
  `D3DDEVICEDESC` (252 bytes, its blend stages and texture operations as
  Direct3D 7's description has them); `IDirect3DViewport3`,
  `IDirect3DMaterial3` and lights as Direct3D 5's; and Direct3D 7's
  device and vertex buffers, as `IDirect3DDevice3` and
  `IDirect3DVertexBuffer`. The device's methods of the same name and
  arguments as Direct3D 7's are those. Its own:
  - `GetCaps`, each description as long as the program's size says;
  - viewports added to it, the one it draws in (`SetCurrentViewport`,
    which `SetViewport2` on it changes too), `NextViewport`, and the
    viewport's `Clear2` (a colour and a depth, as asked);
  - render states as Direct3D 5's (the texture's handle, blend, filters
    and addressing going to the first stage);
  - light states: the material by its handle, and the ambient light,
    fog and `COLORVERTEX` as Direct3D 7's render states;
  - textures set and got as `IDirect3DTexture2`, the surface's own;
  - lighting: Direct3D 6 has no `LIGHTING` state, so a draw lights its
    vertices when they have normals and its flags don't say
    `D3DDP_DONOTLIGHT`;
  - `DrawIndexedPrimitiveVB`'s indices, into the whole buffer.
- **`directx/dinput.cpp`: DINPUT.dll**, DirectInput up to DirectX 7.
  - Made by `DirectInputCreateA`, `DirectInputCreateEx`, or
    `CoCreateInstance` with `CLSID_DirectInput` for any of its
    interfaces, which the program then `Initialize`s.
  - The system mouse (3 axes, 4 buttons) and keyboard (256 keys by scan
    code), read through the program's data format
    (the `c_dfDIMouse` and `c_dfDIKeyboard` kinds, or its own).
  - Read either as an immediate state (relative or absolute axes) or as a
    buffer of changes (`DIPROP_BUFFERSIZE`, `GetDeviceData`).
  - A key is its scan code, an extended key's with 0x80 (the up arrow,
    0x48 extended, is `DIK_UP`, 0xc8), as DirectInput numbers them.
  - `DirectInput::mouseHeld` tells the engine when the program has the
    mouse acquired exclusively: it reads the mouse's movement then, and
    Windows' pointer is hidden, so the engine holds the mouse in its
    window for it.
  - Joysticks the engine plugs in (`DirectInput::connectJoystick`), a
    game controller each as `Joysticks::fromGamepad` describes it
    ([joystick.md](joystick.md)):
    - listed by `EnumDevices` as gamepads (`DIDEVTYPE_JOYSTICK`, subtype
      `DIDEVTYPEJOYSTICK_GAMEPAD`), under instance and product GUIDs of
      Reluva's own, since Windows makes them up for each joystick;
    - X, Y and Z, then the rotations about them (Rx, Ry, Rz) for
      `Joysticks::State`'s R, U and V; its buttons; the hat as a POV;
    - read through the program's data format (`c_dfDIJoystick`'s kind),
      a hat it hasn't reading as centred (-1), a slider leaving 0;
    - each axis's range (`DIPROP_RANGE`, 0 to 65535 at first), dead zone
      and saturation (in ten-thousandths of the way from the centre to an
      end), for one axis by its offset or identifier, or all;
    - `Poll` answers `DI_NOEFFECT`, as it isn't needed, and takes the
      state; `EnumObjects` lists the axes, hat and buttons;
    - a device made for a joystick that is then unplugged is lost
      (`DIERR_INPUTLOST`), even once it's plugged back in.

## How it works

### Drawing quickly

How it's kept quick, each change giving the same pixels:
- A draw's triangles are drawn by rows on as many threads as there are
  processors (`RowThreads`). Each thread takes groups of 8 rows, dealt
  round, and draws every triangle there in order. Small draws stay on
  one thread. `DirectX::drawThreads` can choose one thread, or threads
  always, which the test uses to check both give the same image. A draw
  done at once (with one thread, or on the GPU) first waits for those
  still queued for the threads, so changing it as the program runs keeps
  the draws in order.
- Threads with nothing to draw sleep, and are woken only once the draws
  given since come to 32K pixels (by their bounding boxes), or something
  waits for them; those awake take each draw as it comes. Waking them for
  every small draw took a fifth of LEGO Island's thread; held, its island
  frames are 12 to 15% quicker on four processors.
- A triangle draw is given to the draw threads as its lit vertices: the
  first thread to come to it clips, projects and culls its triangles,
  for all of them, so the program's thread doesn't (a fifth of LEGO
  Island's). On four processors the island is no quicker for it, as its
  frames are then drawn as fast as the draw threads can; with more, it
  leaves the program's thread free. (Each thread setting up a share of
  the triangles, the others waiting for it, was far slower: every
  thread held to the slowest at each draw.)
- Each row is filled from its first inside pixel to its last; the edge
  tests are only made at the ends.
- The depth test comes before a pixel's attributes are worked out.
- Samplers are set up per triangle: the mip level, and power-of-two
  wrapping by mask. Bilinear sampling indexes directly when all four
  texels are inside.
- Stages that only select or modulate plain arguments (all of LEGO
  Alpha Team's) are combined from sources picked once per draw. The general
  path handles the rest.
- Targets, depth buffers and textures are read and converted through
  tables (`ArgbConverter`), also for presenting a frame.
- With SSE2 (every x86-64 build), rows go four pixels at a time
  (`Draw::span4`) where a draw's pixels take the quick stages into a
  16- or 32-bit RGB target, with no colour key, the usual blend or
  none, and linear, vertex or no fog: all of LEGO Alpha Team's. The depth
  test on a 16-bit buffer, bilinear or point sampling of wrapping
  power-of-two textures (`sample4`, 16-bit channels), the stages, fog,
  blending and the conversion to the target are each the scalar code's
  operations in the same order, so the same bits (no fused
  multiply-adds either way). Anything else falls back to one pixel at
  a time within the group.

### Software first

Software first, rather than `gfx::Renderer3D`: programs such as LEGO
Alpha Team lock and blit surfaces as well as drawing into them, and doing
both in one place keeps them consistent. It also lets the frames be
checked without a GPU.

### Drawing on the GPU

With `DirectX::DrawThreads::kGpu`, triangles are drawn on the GPU by the
software rasterizer's own rules (`dx::GpuRaster`, `directx/gpu_raster.cpp`,
`directx/shaders/rasterize.comp`), as the Glide stand-in's GPU backend
does ([glide.md](../graphics/glide.md#the-gpu-backend)), through
`gfx::Compute` on a GPU device of its own. Where there's none, the first
draw finds out, says so in the process's output (as it names the GPU when
there is one), and `drawThreads` becomes `kAuto`. LEGO Island uses it unless
its *3D drawn by* setting is *The processor*; `reluva-tool legoisland run -gpu`
does too.

- **Set-up on the CPU, as the software one does it** (`Draw::rasterize`'s
  own steps, in doubles): each triangle's pixels on each row, exactly, so
  which pixels are drawn is the same by construction; the planes of z,
  1/w and the attributes divided by w; each stage's mip level and its
  filter.
- **Batches and tiles.** A draw's state goes into a record (a new one
  only when it changes), each triangle into the batch with its rows'
  spans. At a flush the batch is binned into 16x16 tiles in drawing
  order; the kernel runs a workgroup a tile, a thread a pixel, through
  the tile's triangles in order, so depth and blending see what the
  earlier ones wrote.
- **The pixel pipeline in the kernel**, from `Draw::shade`, `sample` and
  `finish`: the depth test, every texture stage operation and argument
  modifier, point and bilinear sampling with the software one's 8-bit
  weights and integer mixing, the address modes and border colour, the
  colour key (the nearest texel's), specular, the alpha test, vertex and
  table fog, every blend factor, and the write to a 565 or X888 target.
  Other targets, and depth buffers other than 2 or 4 bytes a pixel, are
  drawn on the CPU, after what's waiting on the GPU.
- **Clears, fills and copies on the GPU too.** A device's clear, a blt's
  colour or depth fill, and a blt copy (unstretched, in the same format,
  keyed by a source colour key or not) onto a surface the GPU keeps go into
  the batch in their turn, the copy with its source's pixels as they are
  then. Other targets, depth buffers other than 2 or 4 bytes a pixel,
  lines and points are drawn on the CPU, after what's waiting on the GPU.
- **Surfaces kept on the GPU.** Each target and depth buffer drawn into
  has a copy there (a word a pixel, a buffer each), and beside it its
  words as the two last agreed. Before a batch, the rows whose memory
  differs from those are sent; after it, nothing comes back until
  something touches the surface's pixels: a lock, a blt from or onto it, a
  device context, a present of the primary. Then the rows the GPU drew
  since are brought back into its memory (`GpuRaster::sync`), for that
  surface alone; a flip, a mode change or restoring surfaces bring back
  every one. A surface gone, or whose memory has moved (a flip), is
  forgotten, what the GPU drew brought back first while the memory is
  still its. On LEGO Island's island this sends next to nothing and
  brings back only the back buffer's drawn rows, once a frame, for the
  present: the depth buffer never comes back.
- **Textures** go into one buffer, as ARGB words with a bit a texel for
  the colour key, kept while their surfaces' versions don't change, and
  started again once it's 256 MB.

Deviations from the software rasterizer:
- **The planes per pixel.** The kernel works each value out at each pixel
  in 32-bit floats; the software one works it out at the row's start and
  adds its step pixel by pixel. A value right at a rounding boundary can
  then come out a step apart: on LEGO Island's island, about 1 pixel in
  130 of a frame is a 565 step off, scattered over textured faces.
- **Depth** is worked out in floats, not doubles: exact for 16-bit depth
  buffers, a little off for deeper ones.
- **The depth buffer's memory** isn't what the GPU drew until something
  reads it, so the process's memory (and a fixed-clock run's state hash)
  differs from the software rasterizer's, with the same frames.

### Scenes for the GPU

An engine whose game allows it can have Direct3D's triangles kept for
it instead (`DirectX::sceneCapture`, `kInstead`), to draw on the GPU.
It's for a game that never reads back what Direct3D drew. Software stays
the default, and is what every other game, the tests and the records
use.

- **What's kept:** for each buffer of the display's flipping chain
  (its primary, back and front buffers), the scene drawn into it until
  it's shown (`DirectX::Scene`). That's each draw's triangles as the
  device had them after clipping, projection and culling: screen x and
  y with pixel centres on whole numbers, z as the viewport maps it, 1/w,
  the colours, and the first stage's texture coordinates. Each draw
  also keeps its render states and its first stage's texture (its top
  level, made once each time the texture changes, with the colour key's
  texels marked) and its fog's colour and mode, as do the clears of the
  target and Z-buffer, and a `Blt` depth fill of the Z-buffer, in order.
  When it's shown, the scene takes the display's gamma ramp too, which
  the frame's pixels have been through already. Draws into any other
  surface (a texture, an off-screen buffer) are drawn in software as
  before.
- **The 2D over it:** a kept draw isn't drawn. Instead the pixels its
  triangles span (each triangle's bounds within the viewport) are filled
  with a key colour, the faintest red, green and blue together
  (`dx::sceneKey`); a colour clear fills its viewport the same way. What
  the program draws or copies there afterwards (gauges, text) replaces
  the key; what it drew before is under the scene, as the triangles
  would have drawn over it. When the buffer is shown, the frame
  (`Frame::pixels`) has alpha 0 where the key is left, and `Frame::scene`
  is the scene, for the engine to draw under the frame. A frame with no
  key left has no scene.
- **Comparing:** with `kAlso` the scene is kept and drawn in software
  too, and at `EndScene` the target as drawn goes into the scene
  (`Scene::software`), for the GPU's picture to be checked against.

## Sources and checks

- **Where the facts come from:** the DirectX 7 documentation, and the SDK
  headers for interfaces, method orders and IIDs; for Direct3D 1 and 2,
  the DirectX 5 documentation and SDK headers (`directx/d3d5.cpp`); for
  Direct3D 6, the DirectX 6 documentation and SDK headers
  (`directx/d3d6.cpp`). That an `IDirectDraw4` surface can be made on the
  program's memory, and that the one primary shown is the latest kept,
  come from Battleship: Surface Thunder, whose hardware renderer needs
  both: its textures' 8-bit sources are on its own memory (made at
  0x441f51), and it tries its 3D device on a second DirectDraw object.
  DirectInput's joysticks are as the DirectX 7 documentation describes
  them; what a program asks of one is Surface Thunder's: it lists the
  attached joysticks, then for each (0x447d00) asks for
  `IDirectInputDevice2A`, gives `c_dfDIJoystick`'s format, sets each
  axis's range to 1 to 65535 and a dead zone, and later calls `Poll` and
  `GetDeviceState` (0x447f90), acquiring it again when it's lost. That
  an absent hat reads as centred is **inferred** from the documentation's
  saying a centred POV reads -1.

- `testDirectX` in `tests/common/windows.cpp` (`common.unit.windows`) checks these, called through
  the vtables: a clear, a Gouraud triangle, the depth test, a textured
  quad with point sampling, and a flip; GDI's text through the back
  buffer's device context; and Direct3D 1's device list, its
  descriptions' sizes and colour models. `testDirect3D1` makes a version 1
  device of a back buffer, clears its viewport to a material's colour,
  draws a square of two triangles from an execute buffer of
  pre-transformed vertices, and loads a texture by its handle.

- The GPU's drawing is checked against the software one's in
  `testDirectX`: the same 35 random triangles, textured, blended and
  depth tested, with a clear, a colour fill and a keyed copy among them,
  each pixel at most a 565 step apart (without a GPU they're drawn as with
  one thread). On LEGO Island, run on the fixed clock with
  `-gpu`, the Information Center's frames (2001, 4001) are the same to the
  pixel, and the island's (6001) a step apart in 2,267 of 307,200.

- `testDirect3D5` checks DirectX 5's Direct3D as LEGO Island reaches it:
  `IDirect3D2` from a DirectDraw object, its devices listed and found,
  and a device made on a surface, with its descriptions, texture formats
  and render states.

- `testDirect3D6` checks DirectX 6's Direct3D as Battleship: Surface
  Thunder reaches it: `IDirect3D3` from `IDirectDraw4`, its devices'
  252-byte descriptions, a surface on the program's memory, a device's
  descriptions in two sizes, a current viewport cleared by `Clear2`,
  light states, a material's handle, a texture by its
  `IDirect3DTexture2`, and a triangle drawn from a vertex buffer by its
  indices.

- `testInput` checks DirectInput's mouse (its state, its movement since
  the last read, its buffer) and keyboard, DirectInput made through
  COM, and a joystick: listed only once plugged in, its capabilities,
  read through `c_dfDIJoystick`'s format with an axis's range and a
  dead zone, and lost once unplugged.
- **Confidence:** published unless marked.

## Used by

- **`legoisland`**: LEGO Island makes its device through DirectX 5's
  Direct3D, for Retained Mode
  ([running.md](../../engines/legoisland/systems/running.md)).

- **`netimmerse`**: LEGO Alpha Team draws through DirectDraw and Direct3D 7
  ([running.md](../../engines/netimmerse/games/legoalphateam/systems/running.md)).
  It doesn't read DirectInput
  ([input.md](../../engines/netimmerse/games/legoalphateam/systems/input.md)).
- **`sith`**: Jedi Knight's DirectDraw, Direct3D 1's devices (when its
  Setup chooses 3D acceleration) and DirectInput, and the scenes kept for
  the GPU ([hosting.md](../../engines/sith/games/jk/systems/hosting.md)).
- **`surfacethunder`**: Battleship: Surface Thunder's DirectDraw 4, made
  through COM; Direct3D 6, for its hardware renderer, the one it picks;
  and DirectInput, also made through COM, from which alone it reads the
  mouse's buttons and its joysticks
  ([running.md](../../engines/surfacethunder/systems/running.md)).
