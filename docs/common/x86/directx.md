# DirectDraw, Direct3D and DirectInput

## What it is

`src/emulation/x86/com.{h,cpp}` makes COM objects programs can call. Each
interface is a vtable of native functions in the program's memory,
dispatching to a C++ object. `directx/` has the objects, written from the
DirectX 7 documentation, DirectX 5's for its Direct3D (`d3d5.cpp`) and
DirectX 8's for Direct3D 8 (`d3d8.cpp`, `d3d8_resource.cpp`). Interfaces, method orders and IIDs are the SDK
headers' (`directx/interfaces.cpp`).

## What Reluva supports

- **DirectDraw:**
  - one adapter with 3D;
  - the modes `DirectX::modes` lists;
  - surfaces in the program's memory, as programs lock them and write to
    them;
  - blits (stretching, colour keys, colour and depth fills) and flipping
    chains;
  - palettes and clippers;
  - a surface's device context (`GetDC`, `ReleaseDC`), for GDI's text
    and bitmaps ([windows.md](windows.md)): colours become the surface's
    pixels, a palettized surface's as its palette's nearest entry;
  - the display's gamma ramp (`IDirectDrawGammaControl`, from any
    surface).

  What reaches the primary surface becomes `DirectX::frame()`, handed to
  the engine, through the gamma ramp. In a window, that's the window's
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
  blocks.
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
    BLENDCURRENTALPHA, the four that modulate and add (MODULATEALPHA_ADDCOLOR
    to MODULATEINVCOLOR_ADDALPHA) and DOTPRODUCT3, mip levels and bilinear
    filtering. PREMODULATE and the two bump maps are drawn as MODULATE,
    and devices never say they do them;
  - colour keys, the alpha test, vertex and table fog, all the blend
    factors, and the depth test into any Z format;
  - the stencil test ([below](#the-stencil-buffer)).
- **`IDirect3D2`'s own devices** (`directx/d3d5.cpp`): besides
  Direct3D 1 and 2's above, `FindDevice` (by GUID and by hardware) and
  `CreateDevice`. The device is the Direct3D 7 one, as
  `IDirect3DDevice2`: its methods of the same name and arguments as
  Direct3D 7's are those; `GetCaps`, `EnumTextureFormats` (each format in
  a `DDSURFACEDESC`) and `GetDirect3D` are DirectX 5's own.
- **`D3D8.dll`**, Direct3D 8, for an engine that asks for
  it (`DirectX::provideDirect3D8`), [below](#direct3d-8).
- **`directx/dinput.cpp`: DINPUT.dll**, DirectInput up to DirectX 7.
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
- **`DINPUT8.dll`**, DirectInput 8, in the same file, for an engine that
  asks for it (`DirectInput::provideVersion8`): it isn't always there, as
  its interfaces take room in the program's memory, which would move what
  the programs hosted without it have in their tests' records.
  - `DirectInput8Create`, or its class through `CoCreateInstance`, gives
    an `IDirectInput8A` or `W`, and that `IDirectInputDevice8A` or `W`.
    None of them can be had from the older objects, nor the older
    interfaces from them.
  - A version other than 0x0800 is refused: a later one with
    `DIERR_OLDDIRECTINPUTVERSION`, an earlier one with
    `DIERR_BETADIRECTINPUTVERSION` *(inferred)*: the documentation names
    both errors but not which versions give them.
  - The mouse and the keyboard are DirectInput 7's, with version 8's
    types: a traditional mouse (0x0212) and an enhanced PC keyboard
    (0x0413). `EnumDevices` lists them by class (all, pointers,
    keyboards) or type, and none with force feedback.
  - `GetDeviceData`'s 20-byte records have an action (`uAppData`) of 0,
    as no action map is ever set.
- **Game controllers**, in both `DINPUT.dll` and `DINPUT8.dll`: up to two,
  as the engine gives them (`DirectInput::setGamepad`); without that call
  none is listed.
  - Each has the axes, buttons and hat WINMM's joysticks have
    ([joystick.md](joystick.md)): X and Y, Z the triggers, X and Y
    rotation the right stick, ten buttons, and a hat, -1 when centred.
  - A pad is a traditional joystick to DirectInput 7, Reluva's choice, as
    Need for Speed III reads what calls itself a gamepad as on or off, and
    a standard gamepad (0x0215) to DirectInput 8; a wheel is a wheel, with
    combined pedals (0x0216) in version 8.
  - `EnumObjects` and `GetObjectInfo` tell of its objects, and the
    mouse's. An object's own offset is where `DIJOYSTATE` or
    `DIMOUSESTATE` has it, Reluva's choice.
  - Data formats are matched by GUID, kind and instance
    (`c_dfDIJoystick`, `c_dfDIJoystick2` or the program's own). Velocities,
    accelerations and forces aren't there and read as 0; a hat the
    controller lacks reads as centred *(inferred)*.
  - Each axis has its range (0 to 65535 until set), dead zone and
    saturation; without them set, none and all of it, Reluva's choice.
  - They are polled devices (`DIDC_POLLEDDEVICE`): `Poll`,
    `GetDeviceState` and `GetDeviceData` read the controller, and the
    buffer gets what changed since the last of them. An event given to
    `SetEventNotification` is never signalled, which `DI_POLLEDDEVICE`
    tells the program.
  - Unplugged, a read answers `DIERR_INPUTLOST` and `Acquire`
    `DIERR_UNPLUGGED` *(inferred)*, until it's back.
- **Not stood in for,** in either version: force feedback (no device says
  it has it), raw calibration mode (taken and ignored), the vendor's and
  product's IDs (`DIPROP_VIDPID`, `DIERR_UNSUPPORTED`). The keyboard's
  `EnumObjects` and `GetObjectInfo`, `FindDevice`, effects, and
  DirectInput 8's action mapping (`EnumDevicesBySemantics`,
  `ConfigureDevices`, `BuildActionMap`, `SetActionMap`, `GetImageInfo`)
  end the run, naming the method.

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

### The stencil buffer

A Z buffer whose format has stencil bits (`DDPF_STENCILBUFFER`) keeps
them beside its depth, and the stencil render states (52 to 59) work on
them, in software and on the GPU:

- **The test** compares the reference with what's there, the reference on
  the left, both through the mask. Then one of three operations changes
  the stencil, for a pixel that fails the test, that passes it but fails
  the depth test, or that passes both, within the write mask. All eight
  operations are there. Only a pixel that passes both is drawn.
- **With the depth test off**, the stencil test still runs, and the depth
  test counts as passed.
- **The alpha test and the colour key come first:** a pixel they drop
  leaves the stencil alone *(inferred)*.
- **`Clear`** clears depth and stencil together or apart. A stencil clear
  with no stencil buffer is ignored (Reluva's own choice).
- **Offered only if asked for.** With `DirectX::offerStencil`,
  `EnumZBufferFormats` lists 24 bits of depth with 8 of stencil above
  them, last, and devices say they do the stencil operations and the
  texture operations past BLENDCURRENTALPHA. It's off by default, as
  programs choose how they draw by these, and no engine sets it yet.
- Scenes kept for the GPU (below) don't keep the stencil states.

### Direct3D 8

`Direct3DCreate8` gives an `IDirect3D8`, whatever SDK version it's
called with. It isn't always there, as its interfaces take room in the
program's memory, which would move what the programs hosted without it
have in their tests' records. No engine asks for it yet.

- **Its device is Direct3D 7's** (`dx::Device8` from `dx::Device`), so
  both draw by the same code. Its textures and surfaces are DirectDraw's
  (`dx::Surface`) with Direct3D 8's interfaces: a texture's first level is
  the same object as the texture, with one reference count for both.
- **What it says it does:** one adapter, with the 16- and 32-bit modes of
  `DirectX::modes`, and one hardware device that transforms and lights,
  with 8 texture stages and 8 streams. It has vertex shaders of version
  1.1 with 96 constants, and pixel shaders of version 1.4 with registers
  that hold -8 to 8.
- **Showing frames:** `CreateDevice` and `Reset` set the mode full screen,
  and the device's end puts the desktop's back. `Present` flips the
  buffers, or copies with the two COPY effects. In a window, it stretches
  the back buffer over the client area.
- **`Reset`** can always be done, whatever the program still holds, and
  the device is never lost: Reluva's own choices.
- **Formats:** the RGB ones to 32 bits, A8 (black), P8 through the
  device's palettes, L8, A8L8, A4L4, DXT1 to DXT5, and depth of 16, 24 and
  32 bits, with stencil in D24S8. DXT2 and DXT4 are read as DXT3 and DXT5:
  their colours come multiplied by alpha already, as the program expects.
  The bump maps V8U8, L6V5U5, X8L8V8U8 and Q8W8V8U8 are for pixel shaders;
  the texture stages' own bump mapping isn't done. A channel a bump map
  hasn't got is 1 *(inferred)*.
- **Vertices** come from stream 0 by an FVF, from several streams by a
  layout made with `CreateVertexShader`, or from the program's own memory
  (`DrawPrimitiveUP`), which leaves stream 0 empty. Only the vertices a
  draw's indices use are transformed, whatever range the program gives.
- **Vertex shaders** (`dx::VertexShader`) run on the processor, the GPU
  drawing too, an instruction at a time for each vertex. Real Direct3D 8
  ran them in software on any card, so a program may count on them being
  there.
  - A shader that does what version 1.1 can't isn't made. One that breaks
    a rule Reluva doesn't need, such as never writing its position, is.
  - Constants are the device's: those a declaration brings
    (`D3DVSD_CONST`) and a function's own (`def`) are written over them
    when the shader is set *(inferred)*. The function's own also hold
    over what the program sets later.
  - The address register is rounded down, as NVIDIA's `ARL` instruction
    for the same processors is. Microsoft's reference says to nearest,
    which it also says of later versions *(inferred)*.
  - What a shader doesn't write is undefined in Direct3D. Here the colour
    is white, the specular black, there's no fog, and points are of
    `POINTSIZE`; distance doesn't scale points *(inferred)*.
  - Each stage takes the coordinates of its own number, whatever its
    `TEXCOORDINDEX`; with `D3DTTFF_PROJECTED`, they're divided by the
    fourth at each vertex, not at each pixel.
- **Pixel shaders** (`dx::PixelShader`) of versions 1.0 to 1.4 take the
  place of the texture stages and of the specular colour's adding
  *(inferred)*; the alpha test, fog and blending follow as before. They
  run on the processor, an instruction at a time for each pixel, with the
  GPU too, so they're slow: what the GPU drew before is brought back
  first.
  - Colours and texture coordinates reach them from a vertex shader or
    the fixed pipeline, at all their four parts and divided at each pixel.
  - The matrix instructions meant for cube textures take a flat texture
    too, by the first two of the three coordinates.
  - One mip level is taken for a triangle, by the coordinates a texture is
    looked up with. Where the shader works those out, it's the largest.
  - A stage without a texture gives black, and registers never written
    are 0. The limits on how many instructions, or registers of a kind in
    one, aren't checked. With flat shading, the specular alpha is still
    interpolated. These are Reluva's own choices.
  - `texm3x2depth` and `texdepth` set the depth, and the depth and stencil
    tests then come after the shader.
- **Cube textures** are sampled by a direction: a texture stage's three
  coordinates, given or generated, or those a shader has. They are drawn
  on the processor, one pixel at a time, with the GPU too.
  - The face is that of the longest coordinate; of equal ones, Z comes
    before Y and Y before X. That is Direct3D 11's rule, as is
    the way from the direction to the texel; Direct3D 8's reference
    leaves it open *(inferred)*. Which way up each face is comes from
    OpenGL's `ARB_texture_cube_map`, taken to be the same *(inferred)*.
  - Each face is filtered by itself, so a seam can show between two.
    `ADDRESSU` and `ADDRESSV` make no difference.
  - One mip level is taken for a triangle, by the part of the sphere its
    three directions span.
  - With all eight stages in use, only the first four cubes have their
    third coordinate: Reluva's own limit.
- **Drawn beyond Direct3D 7:** `COLORWRITEENABLE`, `BLENDOP` (least and
  most leave the blend factors out *(inferred)*), the MULTIPLYADD and LERP
  operations with their third argument, the temporary register, `ZBIAS`,
  and points of a size, as sprites or scaled by distance, up to 64 pixels.
  All but the last two are drawn one pixel at a time on the CPU, with the
  GPU too.
- **`ZBIAS`** moves a triangle or a point nearer by 1/65536 of the depth
  range for each step: Reluva's own choice, as the reference gives only
  the order.
- **State blocks:** what's set between `BeginStateBlock` and
  `EndStateBlock` is recorded and not set *(inferred)*. The pixels' and the
  vertices' states are Direct3D 9's lists of them; `FOGENABLE`, which is
  in neither, is taken as both's *(inferred)*.
- **`GetInfo`** answers `S_FALSE`, as the retail DirectX does.
  `GetRasterStatus` is in the vertical blank every other time it's asked,
  so that a program waiting for either goes on: Reluva's own choice.
- **Refused**, with `D3DERR_INVALIDCALL`: volume textures, multisampling,
  and vertices with blending weights.
- **Taken and not done:** clip planes, the hardware cursor, the level of
  detail (`SetLOD`, `MIPMAPLODBIAS`), and line patterns. The device's
  capabilities don't have them.
- **Not stood in for:** `ProcessVertices`, `CreateAdditionalSwapChain` and
  the curved surfaces' methods end the run, naming the method.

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
its *3D Drawn By* setting is *The Processor*; `reluva-tool legoisland run -gpu`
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
  `finish`: the stencil and depth tests, every texture stage operation and argument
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

- **The stencil buffer and the texture operations** are from Microsoft's
  published Direct3D 9 reference (*Stencil Buffer Techniques*,
  `D3DSTENCILOP`, `D3DTEXTUREOP`) and the Windows SDK's `d3dtypes.h`,
  `d3dcaps.h` and `ddraw.h`. The two disagree on whether DOTPRODUCT3 as a
  colour operation sets alpha too: Reluva leaves alpha alone, as the
  reference says of DirectX 6 and 7.
- `tests/common/direct3d.cpp` (`common.unit.direct3d`) checks them, on one
  thread and on the GPU: what's offered; each stencil operation on each
  outcome; the masks, the alpha test and the clears; the texture
  operations' results; and random triangles counted in the stencil, the
  same on one thread, several and the GPU. No program has used them yet.
- **Direct3D 8** is from the DirectX 8.0 SDK's `d3d8.h`, `d3d8types.h` and
  `d3d8caps.h` (interfaces, method orders, IIDs, structures, constants)
  and Microsoft's published references: Direct3D 8's in Windows CE .NET
  4.2's documentation (methods, render states, texture stage states and
  their defaults), and Direct3D 9's (*Point Sprites*, `D3DBLENDOP`, the
  compressed formats' blocks, the state blocks' lists, and the *Vertex
  Shader* and *Pixel Shader References*, with what each instruction of
  versions 1.1 to 1.4 does). The address
  register's rounding is from the published specification of
  `NV_vertex_program`, OpenGL's extension for the same processors. A
  cube texture's faces are from `D3DCUBEMAP_FACES`, the specification of
  `ARB_texture_cube_map` and Microsoft's *Direct3D 11.3 Functional
  Specification* (7.18.7). The Windows CE and Direct3D 9 references
  disagree on the default of `AMBIENTMATERIALSOURCE`: Reluva has Direct3D
  9's, the material *(inferred)*. The places of `SetTransform` and
  `SetRenderState` are also as
  [Murder on the Orient Express](../../engines/awe/games/motoe/REVERSE_ENGINEERING.md)
  calls them.
- `tests/common/direct3d8.cpp` (`common.unit.direct3d8`) checks it, on one
  thread and with the GPU: what's offered and refused; frames shown full
  screen and in a window; references; each kind of format; mip levels;
  buffers, streams and layouts; vertex and pixel shaders, by each
  instruction's result as a colour drawn; cube textures, each quarter of
  each face; the states Direct3D 7 hasn't got; points; render targets and
  copies; state blocks and lights. No game has run on
  it yet.
- **Where the facts come from:** the DirectX 7 documentation, and the SDK
  headers for interfaces, method orders and IIDs; for Direct3D 1 and 2,
  the DirectX 5 documentation and SDK headers (`directx/d3d5.cpp`); for
  DirectInput 8, Microsoft's published reference (`DirectInput8Create`,
  `IDirectInput8`, `DIDEVICEOBJECTDATA`; for controllers `SetProperty`,
  `EnumObjects`, `Poll`, `DIJOYSTATE`) and the Windows SDK's `dinput.h`
  for its method orders, GUIDs, types and structures.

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

- `testInput` checks DirectInput's mouse (its state, its movement since
  the last read, its buffer) and keyboard. `testInput8` checks
  DirectInput 8's: both ways to make it, the versions and interfaces
  refused, the devices listed by class and type, the Unicode names, a
  buffer of 20-byte records and a key. `testInputGamepads` checks the
  controllers: listed in both versions, their objects, a data format with
  objects they lack, ranges, dead zones and saturation, the buffer, and
  one unplugged. No game has run on DirectInput 8 or the controllers yet.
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
