# DirectDraw, Direct3D and DirectInput

## What it is

`src/emulation/x86/com.{h,cpp}` makes COM objects programs can call. Each
interface is a vtable of native functions in the program's memory,
dispatching to a C++ object. `directx/` has the objects, written from the
DirectX 7 documentation, DirectX 5's and 6's for their Direct3D
(`d3d5.cpp`, `d3d6.cpp`, `legacy.cpp`) and DirectX 8's for Direct3D 8
(`d3d8.cpp`, `d3d8_resource.cpp`). Interfaces, method orders and IIDs
are the SDK headers' (`directx/interfaces.cpp`).

## What Reluva supports

- **DirectDraw:**
  - one adapter with 3D;
  - the modes `DirectX::modes` lists
    ([display modes](windows.md#display-modes)), those of 8 bits among
    them once an engine asks for them (`DirectX::offerPalettized`);
  - each mode listed with the pitch a surface that wide is made with, its
    row rounded up to 8 bytes (2736 at 1366 wide at 16 bits);
  - surfaces in the program's memory, as programs lock them and write to
    them;
  - blits (stretching, colour keys, colour and depth fills) and flipping
    chains;
  - palettes, and clippers: a window, or a list of rectangles that `Blt`
    keeps within;
  - surfaces listed, duplicated (but for the primary, those drawn to in 3D
    or with others attached, and Z buffers), in the program's own system
    memory, and with its private data;
  - no overlays, as many cards of the time had none: making one is refused
    as having no hardware for it, and no surface is one;
  - mode tests, which find every mode listed good;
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
  - **Picking** (`Pick`, `GetPickRecords`): each triangle of a buffer at a
    point, with its place in the buffer and its depth there.
  - **Matrices** by handle (`CreateMatrix`, `SetMatrix`), and
    **materials** by handle.
  - **Textures:** a texture surface's `IDirect3DTexture` and
    `IDirect3DTexture2` are its own: `GetHandle`, and `Load` copying
    another's pixels and palette.
- **Direct3D 2 and 3's devices** (DirectX 5 and 6): `IDirect3D2` and
  `IDirect3D3` find (`FindDevice`, by GUID and by hardware) and make the
  Direct3D 7 device, as `IDirect3DDevice2` or `IDirect3DDevice3`. The
  methods named as Direct3D 7's, with its arguments, are those. Their own:
  - drawing by vertex type (2) or vertex format (3), from strided data and
    vertex buffers, and a vertex at a time (`Begin`, `BeginIndexed`,
    `Vertex`, `Index`, `End`);
  - the render states Direct3D 1's device has, on the first stage: in 3
    the texture handle is ignored, as `SetTexture` is there instead;
  - light states, `GetStats` (all zeros), `SwapTextureHandles`,
    `ComputeSphereVisibility`, and descriptions of the size asked for (172,
    204 or 252 bytes).
- **Viewports, lights and materials as objects** (Direct3D 1 to 3,
  `directx/legacy.cpp`):
  - a viewport's area, and the part of the clip volume it shows
    (`D3DVIEWPORT2`'s, or as `D3DVIEWPORT`'s scales leave it);
  - `Clear` to the background material's colour, and `Clear2` with a
    colour, depth and stencil value;
  - `TransformVertices`, with its clip flags and extent;
  - lights, which light what's drawn through the viewports they're added
    to. Vertices are lit if they have normals and aren't transformed,
    there's a light material, and `D3DDP_DONOTLIGHT` isn't given.

  A background depth surface is kept but not copied in by `Clear`.
  `LightElements` returns unsupported.
- **Vertex buffers** (`IDirect3DVertexBuffer` and `7`), their
  `ProcessVertices` transforming and lighting into another. A vertex
  behind the viewer isn't clipped when that one is drawn.
- **8-bit surfaces and the Ramp device** (`directx/palettes.cpp`): the
  software devices draw into palettized surfaces
  ([how](#into-8-bits)). Direct3D 1 and 2 have the Ramp device, the
  monochromatic lighting model's: made for any program that asks for it by
  its GUID, found by its colour model, and listed once an engine calls
  `DirectX::offerPalettized`. Not for every game, as one that chooses
  among what's listed may take it. Its textures are of 8 bits only.
- **Direct3D 7:** RGB emulation and HAL devices, vertex buffers and state
  blocks. The drawing is a software rasterizer (`directx/raster.cpp`),
  which Retained Mode's stand-in draws through too, its vertices the
  host's ([d3drm.md](d3drm.md#drawing)):
  - the fixed-function pipeline: transforms, lighting (a lit colour
    clamped to 0 to 1 at the vertex), materials and their vertex-colour
    sources, and texture coordinate generation and
    transforms;
  - vertex blending between world matrices, Direct3D 8's by index too,
    on a machine said to have it ([below](#vertex-blending));
  - clipping to the view volume and to 6 planes of the program's own
    (`SetClipPlane`), and culling by winding; a flat-shaded
    triangle keeps its first vertex's colour however clipping cuts it;
  - pixel centres at whole coordinates, with a top-left fill rule;
  - perspective-correct interpolation;
  - up to 8 texture stages with all the D3D7 operations but PREMODULATE,
    bump mapping among them, mip levels and bilinear filtering (not
    anisotropic);
  - colour keys, the alpha test, vertex and table fog, all the blend
    factors, the depth test into any Z format, and the stencil test and
    its eight operations;
  - for [OpenGL's stand-in](opengl.md), which draws through the same pixel
    code: a colour mask, logic operations, a polygon stipple, and stage
    operations of three arguments.
- **Texture formats:** 565, 1555, 4444, 555, 8888 and X888; palettized
  (8 bits, with alpha in a palette made with `DDPCAPS_ALPHA`); luminance
  (L8, A4L4, A8L8); bump maps (V8U8, L6V5U5, X8L8V8U8); and compressed
  (DXT1 to DXT5, `directx/formats.cpp`). **Z buffers** of 16, 24 and 32
  bits, and 24 with 8 of stencil.
  - An engine can have only the RGB ones and the Z buffers without
    stencil offered (`DirectX::formats`, `kPlain`). The games hosted so
    far do, having been checked with those.
  - Direct3D 1 and 2 are given the RGB ones alone, whatever the setting.
  - A compressed surface is copied to another of its format by whole
    blocks, and read by any blit. One that would compress is refused, and
    so is any other FourCC.
- **`D3D8.dll`**, Direct3D 8, for an engine that asks for
  it (`DirectX::provideDirect3D8`, or `MediaLibraries::Machine::directX8`),
  [below](#direct3d-8).
- **`directx/dinput.cpp`: DINPUT.dll**, DirectInput up to DirectX 7.
  - The system mouse (3 axes, 4 buttons) and keyboard (256 keys by scan
    code), read through the program's data format
    (the `c_dfDIMouse` and `c_dfDIKeyboard` kinds, or its own).
  - Read either as an immediate state (relative or absolute axes) or as a
    buffer of changes (`DIPROP_BUFFERSIZE`, `GetDeviceData`).
  - A key is its scan code, an extended key's with 0x80 (the up arrow,
    0x48 extended, is `DIK_UP`, 0xc8), as DirectInput numbers them.
  - Their axes, buttons and keys are listed and described (`EnumObjects`,
    `GetObjectInfo`), under English names of Reluva's own.
  - No device gives forces, a controller neither: no effects are listed or made, and the rest of
    force feedback answers `DIERR_UNSUPPORTED` *(inferred)*. A device is
    never found by name (`FindDevice`).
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
  - `EnumObjects` and `GetObjectInfo` tell of its objects. An object's own offset is where `DIJOYSTATE` or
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
  product's IDs (`DIPROP_VIDPID`, `DIERR_UNSUPPORTED`). DirectInput 8's
  action mapping (`EnumDevicesBySemantics`,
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
  `DirectX::modes` ([display modes](windows.md#display-modes)), and one
  hardware device that transforms and lights,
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
  The bump maps V8U8, L6V5U5, X8L8V8U8 and Q8W8V8U8 are for pixel shaders:
  the device doesn't say that its texture stages do bump mapping. A channel a bump map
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
  `BLENDOP` and the temporary register are drawn one pixel at a time on
  the CPU, with the GPU too.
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
  and, without [vertex blending](#vertex-blending), declarations with
  blend weights or indices for the fixed function.
- **Taken and not done:** the hardware cursor, the level of detail
  (`SetLOD`, `MIPMAPLODBIAS`), line patterns, and, without
  [user clip planes](#user-clip-planes), clip planes. The device's
  capabilities don't have them.
- **Additional swap chains** (`CreateAdditionalSwapChain`, an
  `IDirect3DSwapChain8`) are for a windowed device, as
  [below](#additional-swap-chains).
- **`ProcessVertices`** transforms and lights into an XYZRHW buffer, as
  [below](#processvertices).
- **Not stood in for:** the curved surfaces' methods end the run, naming
  the method.

### Additional swap chains

`CreateAdditionalSwapChain` makes back buffers of their own, shown by the
chain's `Present` in a window of the program's, as the device's own are
in its window: for a program drawing several views, as an editor does.

- **Its parameters** are `CreateDevice`'s, and are settled the same way:
  no back buffers become one, and in a window no size becomes the client
  area's, both written back, as Microsoft's page says. The window is
  `hDeviceWindow`, or the device's focus window without one.
- **Refused**, with `D3DERR_INVALIDCALL`: a chain full screen, any chain
  of a full-screen device, multisampling, and what `CreateDevice` refuses
  of the swap effect, the count and the format. A full-screen device's
  front is the display, where a window's part can't be shown: Reluva's own
  choice, as Microsoft's page says only that one chain at most is full
  screen. A device `Reset` full screen since refuses the chain's
  `Present`.
- **No depth buffer** comes with a chain, whatever
  `EnableAutoDepthStencil` says: `D3DPRESENT_PARAMETERS`'s page has the
  device make it for itself *(inferred)*.
- **Its back buffers** are render targets of the device's, for
  `SetRenderTarget`; `GetBackBuffer(index, type, out)` gives them out as
  the device's does. `Present(source, destination, window, region)`
  copies the first into the window's part of the desktop, the window the
  call names if it names one, and turns the buffers as the device's
  `Present` does. The region is passed over.
- **Its interface** is defined at the first chain made, not with the
  device's: its five natives would move the addresses that later natives
  get, in every program that never makes one.
- `testSwapChains` in `tests/common/direct3d8_gaps.cpp`
  (`common.unit.direct3d8_gaps`) makes a chain in a window beside the
  device's, on one thread and with the GPU: its parameters written back,
  its interface by its IID and `IUnknown`'s, a frame of each shown in its
  own window and the chain's in the device's, two back buffers in turn,
  and what's refused, with no natives added until a chain is made.

### ProcessVertices

`ProcessVertices(first source vertex, first destination, count,
destination, flags)` puts the current vertices through the pipeline a
draw would, and writes them into a vertex buffer whose FVF is XYZRHW, as
Microsoft's `ProcessVertices` pages have it. It's Direct3D 7's
`ProcessVertices` underneath (`dx::Device::processVertices`).

- **By an FVF or a layout**, from the streams: transformed by the world
  (blended, with [vertex blending](#vertex-blending)), view and
  projection, put on the viewport, and lit while `LIGHTING` is on, fog in
  the specular's alpha. A vertex outside the view volume is left in clip
  space while `CLIPPING` is on, as the pages say; triangles aren't
  clipped.
- **By a vertex shader**: its position put on the viewport the same way,
  its two colours, and as many of each set of its texture coordinates as
  the destination's FVF has room for.
- **`D3DPV_DONOTCOPYDATA`** (1): only what's worked out is written: the
  place, and the colours if they're lit *(inferred)*: the pages say only
  that what the processing doesn't touch isn't copied. Without it, the
  colours and texture coordinates are copied too.
- **Left out:** texture coordinates are copied as they are, not
  generated or transformed by the stages' states; the clip codes the
  pages say are kept with the buffer, which a program can't read; point
  sizes. `D3DERR_INVALIDCALL` for a destination without XYZRHW or too
  small, an XYZRHW source, no vertex shader or stream, or no vertices.
  Real Direct3D 8 asks for a device of software vertex processing; this
  one takes any *(inferred)*.
- `testProcessVertices` in `tests/common/direct3d8_gaps.cpp` checks the
  places on the screen to the bit, a vertex left in clip space and
  projected with `CLIPPING` off, the colours and coordinates copied and
  not, the colour lit by the ambient light, the world matrix, a vertex
  shader's outputs, the refusals, and a triangle drawn from what was
  processed.

### User clip planes

The planes `SetClipPlane` gives, each clipping while its bit of
`CLIPPLANEENABLE` (152) is on: what's on its negative side, where
Ax + By + Cz + Dw < 0, isn't drawn. They're there only with
`DirectX::userClipPlanes` (`MediaLibraries::Machine::userClipPlanes`,
[media-libraries.md](media-libraries.md)), off by default, as with
[vertex blending](#vertex-blending): a program that reads the caps may
draw another way when it finds planes, so the games hosted without it keep
their tests' records. No host turns it on yet. Direct3D 7's planes clip
whatever the switch says.

- **What the device says:** `MaxUserClipPlanes` 6, as Direct3D 7's
  device; 0 without the switch. `D3DPMISCCAPS_CLIPPLANESCALEDPOINTS`
  isn't said, as a point is clipped by its centre.
- **Where the planes are**, as Microsoft's `SetClipPlane` page has it: in
  the world for the fixed function, taken to clip space by the inverse of
  the view and projection, as Direct3D 7's are; in clip space for a
  vertex shader, as they're given.
- **What's clipped:** triangles cut along each plane, as the view volume
  cuts them, then lines; a point not drawn when its centre is outside.
  Vertices that come transformed (XYZRHW) aren't clipped.
- **Without the switch,** `SetClipPlane` keeps any index's plane for
  `GetClipPlane`, and nothing is clipped, as before the switch. With it,
  an index past 5 is refused with `D3DERR_INVALIDCALL`.
- **Left out:** state blocks don't record the planes, as Direct3D 7's
  don't.
- `testClipPlanes` in `tests/common/direct3d8_gaps.cpp` draws with the
  switch off and on, on one thread and with the GPU: the caps, a plane
  through the middle clipping half a square, the plane in the world
  moving with the view, a vertex shader's in clip space whatever the
  matrices, `CLIPPLANEENABLE` off, a line and two points.

### Vertex blending

Skinning in Direct3D 7's and 8's fixed function: each vertex taken to the
camera by several world matrices, and the results added up by its
weights. It's there only with `DirectX::vertexBlending`
(`MediaLibraries::Machine::vertexBlending`,
[media-libraries.md](media-libraries.md)), off by default. A program
that reads the caps may draw its models another way when they say it
blends, so the games hosted without it keep their tests' records; and
with it off, `VERTEXBLEND` changes nothing, whatever a program sets.
No host turns it on yet.

- **What the devices say:** Direct3D 7's `wMaxVertexBlendMatrices` 4 (in
  `D3DDEVICEDESC7` at byte 214, after `wMaxUserClipPlanes`), Direct3D 8's
  `MaxVertexBlendMatrices` 4 and `MaxVertexBlendMatrixIndex` 255, as
  software vertex processing has; 0 without the switch.
  `VertexProcessingCaps` doesn't say `D3DVTXPCAPS_TWEENING`.
- **The blend:** `VERTEXBLEND` (151) 1, 2 or 3 takes that many weights
  from each vertex's betas, the floats after x, y and z (`D3DFVF_XYZB1`
  to `XYZB5`). It blends that many world matrices and one more, whose
  weight is what the others leave of 1. Direct3D 7's matrices are
  `WORLD` (1) and `WORLD1` to `WORLD3` (4 to 6), Direct3D 8's
  `D3DTS_WORLDMATRIX(0)` to `(3)` (256 to 259). The vertex and its normal
  are each taken to the camera by each matrix times the view, and added
  up by weight; the same as blending the matrices, as the blend is
  linear. Lighting, fog and generated texture coordinates then take the
  blended position and normal, and `NORMALIZENORMALS` normalizes the
  normal after the blend. Direct3D 8's `0WEIGHTS` (256) takes one
  matrix at weight 1.
- **A vertex with fewer betas than the state asks for** is blended by
  those it has; with none (`D3DFVF_XYZ`), it's drawn by the world matrix
  alone. One with more takes the first ones the state asks for
  *(guessed)*: Microsoft's pages say only that a vertex must have the
  weights the state asks for.
- **By index** (Direct3D 8): with `INDEXEDVERTEXBLENDENABLE` (167) and
  `D3DFVF_LASTBETA_UBYTE4` (0x1000), the last beta is four bytes, the
  first matrix's index the lowest, each naming `D3DTS_WORLDMATRIX(0)` to
  `(255)` (256 to 511). Without the state, the indices are passed over
  and the matrices are 0 to 3, as Microsoft's page says; without the
  bytes, the state does nothing *(guessed)*.
- **Declarations** (Direct3D 8): a `CreateVertexShader` layout without a
  function may have `D3DVSDE_BLENDWEIGHT` (1) as `FLOAT1` to `FLOAT4`
  and `D3DVSDE_BLENDINDICES` (2) as `UBYTE4`, the type Microsoft's page
  gives for them. They're gathered after the position as an FVF's betas
  are, and drawn as that FVF.
- **What's the same:** a draw that blends nothing (blending off, the
  state `DISABLE`, a vertex without betas, `0WEIGHTS` without an index)
  goes by the same arithmetic as without the switch, to the bit. Only a
  blended vertex's position is worked out another way: taken to the
  camera, then by the projection.
- **Left out:** `TWEENING` (255), which blends two positions from a
  declaration's second stream by `TWEENFACTOR`: drawn by the world matrix
  alone, as with `DISABLE`. `D3DFVF_LASTBETA_D3DCOLOR` (0x8000), which is
  Direct3D 9's. Points scaled by distance (`POINTSCALEENABLE`) measure it
  by world matrix 0 alone. Vertex shaders do their own blending, by
  their code. Direct3D 7 has no index; its `0x1000` bit is reserved, and
  not read.
- `testBlending` in `tests/common/direct3d.cpp` (`common.unit.direct3d`)
  takes vertices through Direct3D 7's `ProcessVertices`, each with the
  switch off and on: the caps; one, two and three weights; fewer and
  more betas than asked for; `TWEENING`; an unblended vertex the same to
  the bit; and a normal half turned by its weights, lit by a light ahead
  of it, at its length and normalized. `testBlending` in
  `tests/common/direct3d8.cpp` (`common.unit.direct3d8`) draws small
  triangles, on one thread and on the GPU, and finds them where the
  blend puts them: one to three weights, `0WEIGHTS` with and without an
  index, two matrices by index and the indices passed over, and a
  declaration's weight, refused without the switch. No game has run with
  it yet.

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
  `finish`: the depth and stencil tests, every texture stage operation and argument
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
- **Surfaces kept on the GPU.** Each block of memory a target or depth
  buffer is drawn into has a copy there (a word a pixel, a buffer each),
  and beside it its words as the two last agreed. The copy goes with the
  memory, at its address and layout, not with the surface: a flip hands a
  chain's memory round its buffers, and the back buffer drawn next finds
  the copy its memory had, so a double-buffered game keeps two copies and
  sends neither again. Before a batch, the rows whose memory differs from
  those are sent; after it, nothing comes back until something touches the
  surface's pixels: a lock, a blt from or onto it, a device context, a
  present of the primary. Then the rows the GPU drew since are brought back
  into its memory (`GpuRaster::sync`), for that surface alone, each run of
  them on its own, so a view at the top and a gauge at the bottom bring
  back neither the rows between. A flip, a mode change or restoring
  surfaces bring back every one. A copy is forgotten once its memory is laid
  out otherwise (a mode), or is no longer the surface's it was last found
  for nor another buffer's of that one's chain (a surface released, or
  `SetSurfaceDesc`'s memory in its place); what the GPU drew is brought back
  first while the memory is still one of theirs. On LEGO Island's island
  this sends next to nothing and brings back only the back buffer's drawn
  rows, once a frame, for the present: the depth buffer never comes back.
  `DirectX::gpuTraffic` counts the bytes sent and brought back.
- **Textures** go into one buffer, as ARGB words with a bit a texel for
  the colour key, kept while their surfaces' versions don't change, and
  started again once it's 256 MB.
- **Supersampling** (`DirectX::supersampling`, K from 1 to 4; LEGO
  Island's `supersampling` setting). A surface's copy on the GPU is K
  times its size each way, its depth buffer's too, and the batch is drawn
  at that size: each triangle is set up from its corners scaled by K and
  moved by (K − 1) / 2, so a pixel's K by K samples sit evenly around its
  own place (whole coordinates, Direct3D's pixel centres), and its mip
  level comes from the samples', a finer one. Clears, fills and copies
  cover each pixel's block, a copy's pixels still the source surface's own.
  Whatever comes back is resolved to the surface's pixels: a colour is each
  channel's mean of its samples, rounded (565's fields, X888's bytes), a
  depth and its stencil the middle sample's ((K − 1) / 2 each way, the
  nearest above and left at an even K), so a depth read back is one the
  scene has. The samples stay on the GPU, with a copy of them beside the
  pixels' words: a pixel whose memory differs from what was last agreed
  (the program's own writes, or what the processor drew there, a line, a
  point, a draw the GPU can't) is sent as a block of its new value, and the
  pixels around it keep their samples. A surface takes the most K at or
  under the setting whose copy has no more than 2²³ samples (8M: 4 at
  640x480, 3 at 1024x768), and its depth buffer the target's.
- **Frames at their detail** (`DirectX::presentDetail`, which LEGO Island
  sets with supersampling). Where the processor copies a supersampled
  surface unstretched onto memory the GPU doesn't keep (a back buffer
  onto the primary, as a game windowed blits its frame), the samples of
  each pixel copied go with it (`GpuRaster::copied`), with the value the
  pixel had. A frame shown then carries, beside its pixels, the
  primary's samples (`Frame::fine`, K times its size each way): a pixel
  whose memory is still the value its samples were copied or resolved
  with is its samples, and any other, one the program or the processor
  wrote since, a block of its own value. Its gamma ramp
  (`IDirectDrawGammaControl`) then isn't applied to the frame but goes
  with it (`Frame::gamma`), for the host to apply as it shows it.
- **What the GPU drew** (`DirectX::markDrawn`, which LEGO Island sets
  with *Edge Smoothing*). A frame then says, a byte a pixel
  (`Frame::drawn`), which pixels are the 3D's, so a host can smooth their
  edges and leave the 2D sharp (System::setFrameMask,
  [graphics-options.md](../graphics/graphics-options.md#how-it-works)).
  A pixel is the 3D's where its memory is still what the GPU left there
  (as for the samples above, so the copies onto the primary are kept at
  1x too), unless the GPU only copied it there from the processor's
  pixels: a blt copy from a surface the GPU doesn't keep marks the pixels
  it writes (those its colour key lets through) the processor's, one from
  a surface it keeps passes on that surface's marks, and a triangle, a
  clear or a colour fill marks them the 3D's again. A triangle marks its
  box, as the processor doesn't know which of its pixels the GPU drew:
  around a character standing on a 2D backdrop, a few of the backdrop's
  pixels count as the 3D's. A colour fill is how games clear the 3D's
  background, so it counts with the 3D.
- **The game's own anti-aliasing** (`DirectX::antialiasing`: 0, the
  default, refuses it as before; 2 to 4, the most samples each way). It is
  answered with supersampling, the larger of it and `supersampling` taken.
  Direct3D 5 to 7 devices then offer full-scene anti-aliasing
  (`D3DPRASTERCAPS_ANTIALIASSORTINDEPENDENT` in the triangles' raster
  caps), and while `D3DRENDERSTATE_ANTIALIAS` is SORTDEPENDENT or
  SORTINDEPENDENT their draws get that many samples each way; the scene's
  order doesn't matter to supersampling, so both are drawn alike.
  Direct3D 8 offers the multisample types up to its square
  (`CheckDeviceMultiSampleType`): a device, swap chain, render target or
  depth buffer can be made with one, a chain only with DISCARD, and
  `GetDesc` says it. While its target has one and
  `D3DRS_MULTISAMPLEANTIALIAS` is on, the device's draws get the fewest
  samples each way that make as many (2x2 for 2 to 4, 3x3 for 5 to 9).
  A target with no type, or the state off, is drawn as before. Drawn on
  the processor, a request is taken and nothing is smoothed. No engine
  sets it: LEGO Island never asks (no ANTIALIAS state from its start to
  its island), and the windows engine's games are drawn on the processor.

Deviations from the software rasterizer:
- **The planes per pixel.** The kernel works each value out at each pixel
  in 32-bit floats; the software one works it out at the row's start and
  adds its step pixel by pixel. A value right at a rounding boundary can
  then come out a step apart: on LEGO Island's island, about 1 pixel in
  130 of a frame is a 565 step off, scattered over textured faces.
- **Depth** is worked out in floats, not doubles: exact for 16-bit depth
  buffers, a little off for deeper ones.
- **Supersampled,** edges and fine textures are smoothed where the software
  one draws each pixel whole; what the processor draws over them is in
  whole pixels, and a copy onto a surface the GPU keeps takes the source's
  resolved pixels, not its samples. A copy onto the primary, or another
  surface the GPU doesn't keep, takes its samples only when shown at
  detail, and only unstretched and in the same format. A pixel written
  over with the very value its samples resolved to keeps them.
- **The depth buffer's memory** isn't what the GPU drew until something
  reads it, so the process's memory (and a fixed-clock run's state hash)
  differs from the software rasterizer's, with the same frames.

### Texture detail

`DirectX::textureDetail` is the player's say over mipmapped textures,
for Direct3D and OpenGL alike: each draw takes it as it's made
(`Draw::detail`). At its defaults (no bias, no trilinear) every texture
is drawn as before. The windows engine sets it from the Graphics page's
*Texture Filtering* and *Texture Detail*
([graphics-options.md](../graphics/graphics-options.md)).

- **The bias** is added to a mipmapped texture's level (one with a mip
  filter and more than one level) before the level is chosen, by the
  game's own rule (POINT the level below, LINEAR the nearest). Whether
  it's magnified or minified, and so which filter, is still the unbiased
  level's. A texture without levels is never moved. The game's own
  `MIPMAPLODBIAS` and `SetLOD` are still taken and not done.
- **Trilinear** blends the two levels about the biased one, by how far
  between them it is, as 8-bit weights like bilinear's; the colour key
  is the nearer level's. It's for a mipmapped texture the game smooths
  (a linear MINFILTER): one drawn by the nearest texel keeps its nearest
  level, as on [the Graphics page's renderer](../graphics/graphics-options.md).
  Not for cube textures. Past the smallest level, the smallest alone.
- **Where the level comes from.** On the processor, one for a triangle,
  as without it (`Draw::lodOf`), so a large triangle in perspective has
  one blend all over it. On the GPU (`kGpu`), with trilinear, each pixel
  takes its own: the rates of its coordinates across x and y, from their
  planes over 1/w's (d(u) = (dU − u dq) / q), make the texels it covers
  by the same measure as a triangle's, the area, and its level half
  their log2. So a floor going into the distance goes through its
  levels smoothly from near to far. A texture's levels are in texture
  memory with a table of them (their count, then each one's place and
  size), which the pixel reads. Each triangle's sampler words carry its
  filter, the table and the bias; without trilinear, the triangle's own
  level as before.
- The measure is the area's, as for a triangle, not the longer of the
  two directions as graphics cards' is: at a slant it takes a finer
  level, sharper and more given to shimmer. Reluva's choice, kept
  so that a flat-on triangle gets the same level both ways.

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

### The rules DirectX 6 brought

- **Stencil:** `(reference & mask) function (stored & mask)`, before the
  depth test. The operation is the failing test's, or the passing one's,
  written through the write mask. A pixel left out by the colour key or the
  alpha test changes nothing *(inferred)*. Without `STENCILENABLE` a drawn
  pixel keeps its stencil. With the depth test off, the stencil test still
  runs, and the depth test counts as passed. Scenes kept for the GPU
  don't keep the stencil states.
- **Bump mapping** (`BUMPENVMAP`): the stage's du and dv, -1 to 1, go
  through its matrix and are added to the next stage's coordinates:
  u + du·M00 + dv·M10, v + du·M01 + dv·M11. `BUMPENVMAPLUMINANCE` also
  multiplies that texture's colour by its luminance times a scale plus an
  offset, clamped to 0 to 1. The stage's own colour passes through.
- **Compressed blocks** of 4x4 pixels: two 565 colours and two bits a
  pixel. The mixes are 2:1 and 1:2, or in DXT1 with the first colour no
  greater than the second, half way and transparent. DXT2 and 3 add four
  bits of alpha a pixel; DXT4 and 5 two alphas and three bits a pixel. DXT2
  and 4 are drawn as 3 and 5: their colours come multiplied by alpha, which
  the program's blending allows for.
- **Attenuation before Direct3D 7:** with d the share of the range left (1
  at the light, 0 at the range), att0 + att1·d + att2·d², at most 1.

### Into 8 bits

Direct3D draws into a palettized surface with the entries the program
leaves it. Each `PALETTEENTRY`'s flags say so: `D3DPAL_READONLY` may be
drawn with, `D3DPAL_RESERVED` may not, and any other is free to be set.

- **Free entries** are set as the draws need colours, and
  `GetEntries` gives them back. They run out: a colour then gets the
  nearest entry, as does one an entry is already near *(inferred)*. An
  entry the program sets again is its own until Direct3D needs it.
- **The RGB devices** set a cube of colours, 6 a side if there's room
  *(inferred)*. Nothing is dithered.
- **The Ramp device** gives each vertex a shade from 0 to 1: the blue of
  its colour, or, lit, what the lights come to, each taken as a grey
  *(inferred)*. The material has a colour for each shade, from
  its ambient to its diffuse colour; if it has a specular one, that takes
  the last quarter, and a lit shade is
  `0.75 × diffuse × (1 − specular) + specular` *(inferred)*. A texture is
  multiplied by the first and has the highlight added. `dwRampSize` is how
  many shades of each colour are asked of the palette; the shading itself
  isn't in steps.
- **Copy mode** (`D3DTBLEND_COPY`) draws a texture's colours unlit, by
  colour and not by index, which is the same when the palettes are, as
  they have to be.

### Into 16 bits

A game asks for dithering with `D3DRENDERSTATE_DITHERENABLE` (26), off
unless it's set; Retained Mode's device asks for it with `SetDither`,
on unless the program turns it off, and its renderer passes that on to
the Direct3D device it draws with. Where the player lets it
(`DirectX::dither`, the Graphics page's *16-Bit Dithering*), what's drawn
into a 16-bit target has a threshold added before each channel's
truncated: the pixel's in a 4x4 ordered (Bayer) pattern, in 16ths, so a
colour between two levels is drawn as a mix of both, in proportion. Off,
or not asked, each channel is rounded to the nearest, as before.

- **Which targets:** any of 16 bits: 565 through the quick paths, others
  (555, 1555, 4444) each channel at its own width, alpha as it is. 32-bit
  and 8-bit targets aren't dithered *(guessed)*.
- **The pattern** is the textbook ordered one, its thresholds' mean a
  half, so a flat colour's mean is what rounding gives it. Cards each had
  their own, and which is unknown *(guessed)*; so it's a look of the
  time, not any one card's.
- **The same on the processor and the GPU:** the same thresholds, by the
  target's pixel. Supersampled, a pixel's samples share its threshold, so
  the pixels read back are as at one sample.
- **Blending** reads back the pixels as they were dithered.
- **Not dithered:** OpenGL; nothing reads `GL_DITHER` yet.

### The card

What DirectDraw and Direct3D say of the card is the generic card's
unless the hosting engine's *Graphics Card* setting (`graphics_card`,
`x86::graphicsCards`, given to `DirectX::useCard`) chooses another. The
generic card is "Reluva DirectDraw" (Direct3D 8's "Reluva Direct3D"),
driver `reluva.drv`, PCI ids 0, 32 MB, textures to 2048 a side, every
format and depth Reluva draws: `common.unit.direct3d_caps` records each
of its answers byte for byte, so a card can't change them unasked. A card
changes only its own devices, Direct3D's HAL and T&L HAL and Direct3D 8's
adapter; RGB Emulation, the Ramp, MMX and Reference devices are
Microsoft's software and answer as they did.

The cards are 3dfx's Voodoo Banshee (`banshee`) and Voodoo3 (`voodoo3`),
from 3dfx's specifications of the two chips:

| What | Where it's said | Banshee, Voodoo3 | Confidence |
| --- | --- | --- | --- |
| Name | `GetDeviceIdentifier`'s and `GetAdapterIdentifier`'s description | "3dfx Voodoo Banshee", "3dfx Voodoo3" | *(guessed)*: the drivers' own strings aren't recorded; the driver stays `reluva.drv` |
| PCI ids | their vendor and device | 0x121a; 3, 5 | *(published)*: the Vendor_ID and Device_ID registers. Voodoo3's register page gives 3, as Banshee's does, but its list of changes says 5 is the high-speed part and 4 the slower; 5 is taken *(inferred)*, and which boards had which isn't said |
| Video memory | `GetAvailableVidMem`, `DDCAPS`, `GetAvailableTextureMem` | 16 MB | *(published)*: each takes 4 to 16 MB; the largest is taken *(guessed)* |
| Largest texture | `dwMaxTextureWidth`/`Height`, `MaxTextureWidth`/`Height` | 256 | *(published)*: the tLOD register's levels, 256x256 down to 1x1 |
| Aspect | `dwMaxTextureAspectRatio`, `MaxTextureAspectRatio` | 8 | *(published)*: `lod_aspect`, square to 8x1 |
| Powers of two | `D3DPTEXTURECAPS_POW2` | both | *(inferred)* from those levels |
| Textures at once | blend stages and simultaneous textures | 1, 2 | *(published)*: Banshee's "combined TMU unit", Voodoo3's "2 TMUs ... dual-texturing"; the stages the same number *(guessed)* |
| 16 bits only | render target and Z depths, Direct3D 8's formats | both | *(published)*: "16-bit RGB (5-6-5) buffer displays only", and a 16-bit Z or W buffer |
| No stencil | stencil caps 0 | both | *(inferred)*: depth biasing "effectively accomplishes the same function as stenciling", and no stencil is described |
| Texture formats | `EnumTextureFormats`, `CheckDeviceFormat` | R5G6B5, A1R5G5B5, A4R4G4B4, R3G3B2, A8, A8R3G3B2, P8, L8, A8L8, A4L4 | *(published)* list, matched to Direct3D's formats *(inferred)* |
| No transform | Direct3D 8's caps and devices | both | *(inferred)*: both set up triangles, with no geometry stage |
| No cube textures | `D3DPTEXTURECAPS_CUBEMAP`, cube formats | both | *(inferred)*: neither describes them |

- **The texture formats** are the specifications' 8- and 16-bit ones that
  Direct3D names and Reluva draws: Intensity is L8, Alpha-Intensity A8L8
  and A4L4. Direct3D 7 lists those of its own list (565, 1555, 4444, P8,
  L8, A4L4, A8L8); R3G3B2, A8 and A8R3G3B2 are Direct3D 8's. Left out: the
  YAB and AYAB compressed formats, which Direct3D has no name for, and
  alpha-palette 8-8, which Reluva doesn't draw. X1R5G5B5 isn't in the
  specifications' list, and whether 3dfx's drivers offered it isn't known
  *(guessed)*. No DXT, so DirectDraw lists no FourCCs.
- **No transform and lighting:** Direct3D 8's caps have no
  `D3DDEVCAPS_HWTRANSFORMANDLIGHT`, no vertex processing caps, lights,
  user clip planes or vertex blending, and vertex and pixel shader
  versions of 0; the zeros a driver gave are *(guessed)*. A device is made
  with software vertex processing only.
- **What's refused:** Direct3D 1 to 7's HAL device on a target that isn't
  of 16 bits (`DDERR_INVALIDPIXELFORMAT`; the software devices still take
  one), and Direct3D 8's display and back buffers that aren't R5G6B5, depth
  buffers other than D16 and D16_LOCKABLE, textures it doesn't take or
  larger than 256, cube textures, and devices with hardware or mixed
  vertex processing, in its `Check` calls and its making of devices,
  swap chains, textures and surfaces alike.
- **What isn't changed:** what's drawn, and how; a 16-bit card's
  dithering is [Into 16 bits](#into-16-bits)'s setting, and its video
  output's filter [The card's video filter](#the-cards-video-filter)'s. The other caps
  (filters, blends, raster caps) stay the generic card's *(guessed)*, the
  W buffer among them unoffered. The display modes keep 32 bits, as both
  chips' 2D draws 8, 15, 16, 24 or 32 bits per pixel *(published)*.
- **Other cards** wait for a datasheet, or a DirectX Caps Viewer dump of
  an owned card, recorded here. 3dfx's Voodoo3 Data Book and its Napalm
  (Voodoo4 and 5) documents are marked confidential, for internal use, so
  nothing is taken from them, and there's no Voodoo4 or 5.

### The card's video filter

The Banshee's and Voodoo3's video output can filter the 16-bit frame as
it's scanned out to the monitor, its `vidProcCfg` filter mode 1, "2x2
dither subtract followed by 2x2 box filter (for 3d only)" *(published)*:
it's what Glide's board does with the same filter
([glide.md](../graphics/glide.md#video-filter), `glide::videoFilter`). With
the player's *Card's Video Filter* (`card_video_filter`, `-video-filter
on`, `DirectX::videoFilter`), and a card that has it, each frame of a
primary of R5G6B5 is shown that way:

- **The dither taken out** is the 4x4 one, which is Glide's 4x4 matrix and
  thresholds, (2k + 1) / 32 of a step, exactly: where the player lets the
  game dither ([Into 16 bits](#into-16-bits)) the pattern drawn is taken
  back out, and where not nothing is, as there's none to take
  *(inferred)*. A frame with dithering let through but not asked for has
  the pattern taken out all the same, as the card can't tell; that it did
  so for Direct3D too *(guessed)*, as 3dfx's documents give the filter
  for the 3D, not which API drew it.
- **The whole primary** is filtered, so the pattern's where it was drawn,
  and then a window's part of it is shown. Where the frame has its samples
  (supersampling) or a scene to be drawn under it, it's shown unfiltered;
  the gamma ramp comes after, as the card's own did *(inferred)*.
- **Where it isn't:** 32-bit and 8-bit primaries, which the cards'
  3D doesn't draw into, the generic card, and the `vidMaxRgbDelta` and
  whether the driver turned the filter on, which aren't known: the delta
  is Glide's 16 levels *(guessed)*, and the filter is the player's choice,
  off by default.

### A Voodoo as the second device

The Voodoo Graphics and Voodoo2 drew 3D alone, beside another card that
drew the desktop, and 3dfx's DirectX driver for them made the board a
second DirectDraw device, past the primary display *(published)*: LEGO
Island's setup names one `%s ( Secondary Device )`. With the player's
*Voodoo as Second Device* (`voodoo_device=voodoo1` or `voodoo2`, one of
the machine rows, off by default; `DirectX::offerVoodoo`), DirectX lists
and draws one:

| What | Reluva's | Confidence |
| --- | --- | --- |
| The list | `DirectDrawEnumerateA`, `W`, `ExA` and `ExW` give the primary (no GUID, "Primary Display Driver", "display"), then the board | *(from the code)* |
| Its entry | a GUID of Reluva's own, the card's description ("3dfx Voodoo Graphics", "3dfx Voodoo2") and `3dfxvoodoo` | *(guessed)*: 3dfx's driver's GUID and strings aren't recorded |
| PCI ids | 0x121a; 1 and 2 | *(published)*: the PCI ID Repository |
| Video memory | 4 MB and 12 MB: the frame buffer's 2 and 4 with 2 and 4 to each texture unit | *(guessed)*: common boards' sizes |
| Textures | 256 a side at 8 to 1, powers of two; one at once, two on the Voodoo2; the Banshee's formats | *(inferred)* from Glide's board and its formats, which are the same |
| Display modes | the 16-bit modes whose front, back and depth buffers fit the frame buffer: to 640 x 480 and 800 x 600 | *(inferred)* |
| The rest | as [The card](#the-card)'s Banshee: 16 bits only, no stencil, no transform | *(inferred)* |

- **One at a time:** a DirectDraw made by the board's GUID makes DirectX
  describe the board's card (`voodooDeviceCard`, not one of the *Graphics
  Card* choices) and its modes; one made by no GUID, or another, the
  primary's card again. Direct3D, surfaces and modes follow the DirectDraw
  made last, as a game makes one at a time *(inferred)*.
- **Drawn by the board's pipeline:** the HAL made on it gives its
  triangles to `glide::Pipeline` through the drawer
  [the MiniGL uses](opengl.md#drawn-by-the-voodoos-pipeline), over copies
  of the 5:6:5 target and its 16-bit Z buffer, with Direct3D's states in
  Glide's: the Z test and writes, alpha test and blending, dithering,
  W-fog from the board's table, filtering, clamping, and one or two
  texture stages of select, modulate, decal and add. Direct3D's pixel centres are on whole numbers,
  Glide's at halves, so each corner moves by half a pixel; Z goes to 0 to
  65535, W as it is. A stage without a texture reads it as opaque white,
  as Direct3D's own pixel code does *(from the code)*.
- **Specular highlights** are a second pass over the same triangles, of
  the vertices' specular colour added to what the first wrote (blending
  one and one, the depth test equal and its writes off, undithered, as
  the first pass's pixels are already 5:6:5), so only where the first
  pass writes depth and doesn't blend. Each channel saturates, as
  Direct3D clamps the sum. Fogged, the highlight is fogged to black,
  the fog factor's share of itself, where Direct3D fogs the clamped sum:
  the same only where no sum is over 1, so such a draw goes to
  Direct3D's code unless the stages' colour is at most the vertices'
  (select and modulate) and no corner's diffuse and specular sum over 1,
  as both are linear across a triangle. Where a pixel at the same depth
  was there before the draw and the draw's own was refused, that pixel
  gets the highlight *(from the code)*.
- **Declined:** a draw it can't draw (stencil, fog by depth, highlights
  it can't add, other operations, a texture it doesn't take) goes to
  Direct3D's code, after the pipeline's pixels are put back, as anything
  else that reads or writes the surfaces does: a lock, a blit, a clear.
  Its scenes aren't kept for the engine's GPU
  ([Scenes for the GPU](#scenes-for-the-gpu)): they're the board's pixels.
- **Textures** go to the board's memory in its own formats, from the
  surface's: 565, 1555, 4444, 332, 8332, A8, L8 as intensity, A8L8 and
  A4L4 as alpha-intensity, and P8 through its palette where the palette is
  opaque (4444 otherwise).
- **Played:** LEGO Island, its *3D Device* on the Voodoo
  ([running.md](../../engines/legoisland/systems/running.md)), to the
  island: all its draws the pipeline's, its specular highlights too.
- **Where it isn't:** the software devices on it draw as on the primary;
  how 3dfx's driver mapped Direct3D's states isn't traced, so the mapping
  is the plain one.

## Sources and checks

- **The Voodoo as the second device:** `common.unit.voodoo_device`
  enumerates DirectDraw's devices in each form, makes the board's by the
  GUID listed, asks its identity, memory and modes and sets them, and
  draws shaded, dithered, depth-tested triangles through Direct3D 7 as a
  program does: the pixels it reads back by `Lock` are the pipeline's
  drawing the same triangles, exactly, into a back buffer whose scenes
  are kept for the GPU too, and a draw the board can't do is Direct3D's
  over them. Its *specular* case draws highlighted triangles on the
  board and on the primary device, whose Direct3D code is the reference:
  unfogged, each channel within a step of 5:6:5, as the board rounds the
  first pass before adding; W-fogged through a perspective projection,
  within two, the board's fog its table's; fogged by depth, or fogged
  with sums over 1, left to Direct3D's code. Its triangles are off the
  pixels' centres, as the board's corners are to a sixteenth of a pixel.

- **The card's video filter:** `common.unit.direct3d_caps`'s *video
  filter* writes a 16-bit primary through `Lock` as a program does, a
  grey in the 4x4 dither of [Into 16 bits](#into-16-bits) and a black and white edge, and reads the frame
  shown: as drawn with the generic card or without the player's say;
  with a Voodoo3 or Banshee and the filter, exactly what
  `glide::videoFilter` gives, its grey's green over fewer levels with its
  mean kept, the edge not averaged across, and no dither taken out where
  none was let through. The filter on every card, or the dither taken out
  whatever the player says, fails it. LEGO Island, run with `reluva-tool
  legoisland run -card voodoo3 -set dither=game` to the island with and
  without `-video-filter on`, runs the same instructions to the same state
  by frame 5100; the island frame's dither grain is smoothed, its edges
  and text kept.
- **Cards:** 3dfx's *Banshee High Performance Graphics Engine*, revision
  1.1 (November 1998, updated December 1999), and *Avenger (a.k.a.
  Voodoo3)*, revision 1.0 (November 1999), whose notices let them be
  copied whole, from bitsavers' `components/3dfx` *(published)*: their
  feature lists, the Vendor_ID and Device_ID registers, the tLOD
  register, the texture formats' table, the colour modes, depth buffering
  and memory. `common.unit.direct3d_caps` calls every caps answer as a
  program does, DirectDraw's `GetCaps` at three sizes, its memory, FourCCs
  and identifiers, Direct3D 1 to 3's and 7's devices, caps, texture and
  depth formats, and Direct3D 8's adapter, caps, every format by use and
  resource, depth matches and multisampling, and records them byte for
  byte for the generic card; with each 3dfx card it checks the table's
  answers and refusals through each interface. Taking any texture format,
  or making a device with hardware vertex processing, on a card fails it.
  LEGO Island, run with `reluva-tool legoisland run -card voodoo3` to the
  island, plays as without it to frame 6000: 4 more instructions are run
  of its 2.6 billion, and 80 of the island frame's 307,200 pixels differ;
  why isn't traced *(seen, not traced)*.
- **Dithering:** `D3DRENDERSTATE_DITHERENABLE`, its number and that it's
  off unless set, are from the DirectX SDK's `d3dtypes.h` and Microsoft's
  `D3DRENDERSTATETYPE` reference *(published)*; `IDirect3DRMDevice`'s
  `SetDither` from its reference. The ordered dither is the textbook
  Bayer matrix. LEGO Island, run with `reluva-tool legoisland run` to the
  island, draws into a 565 target with dithering asked for through its
  device: with `-set dither=game` about a quarter of the island frame's
  pixels move by a level, the bands of its shading broken up, and the
  game's instructions run are the same; on the processor and the GPU the
  frames differ in under 1% of pixels, by a level. `common.unit.direct3d`'s
  *dither* draws a grey between two levels on one thread, several and the
  GPU: dithered pixel by pixel as the pattern says only with both the
  player's and the game's say, its mean kept, a 555 target as well, a
  32-bit one never, and at 2x2 samples the same pixels. Dropping the
  thresholds from the four-pixel loop, or from the GPU's kernel, failed it.
- **The stencil buffer and the texture operations** are from Microsoft's
  published Direct3D 9 reference (*Stencil Buffer Techniques*,
  `D3DSTENCILOP`, `D3DTEXTUREOP`) and the Windows SDK's `d3dtypes.h`,
  `d3dcaps.h` and `ddraw.h`. The two disagree on whether DOTPRODUCT3 as a
  colour operation sets alpha too: Reluva sets it, as the headers say
  *(inferred)*.
- `tests/common/direct3d.cpp` (`common.unit.direct3d`) checks them, on one
  thread and on the GPU: what's offered; each stencil operation on each
  outcome; the masks, the alpha test and the clears; the texture
  operations' results; and random triangles counted in the stencil, the
  same on one thread, several and the GPU. No program has used them yet.
- **The GPU's copies across flips** are Reluva's own design, from how
  `Flip` is documented in the DirectX SDK (each buffer of the chain takes
  the next one's memory). `common.unit.direct3d`'s *flips on the gpu*
  draws into a primary's back buffer through Direct3D 7 for four frames
  and checks `gpuTraffic` after each flip: two copies made and no more,
  two bands brought back as their own rows and not those between, a row
  the program wrote itself sent before the next draw over it, and the
  pixels shown each time. Keyed by surface instead, it fails at the third
  frame. No game has been measured with it here.
- **Supersampling** is Reluva's own design, the mean of a pixel's samples
  being the published idea of supersampling. `common.unit.direct3d`'s
  *supersampling on the gpu* draws a white quad whose edge is at x = 10.25
  and reads back pixel 10 at 1x to 4x: 255, 128, 170 and 191, the share of
  its samples left of the edge; its depth is the inside's at its middle
  sample. A pixel the program writes stays as written; the quad drawn
  again leaves the edge pixel as it was (sending its whole row as blocks
  instead made it lighter, and failed). A black quad drawn over part of the
  written pixel gives the mean of the two in the shares worked out by
  hand. A colour fill and a copy keep sharp edges, and a 565 target's
  fields are averaged each on its own. Mutations checked: depth averaged
  instead fails. LEGO Island on its island, at 2x on lavapipe, drew its
  edges smoothed (about 21,000 pixels differing from 1x a frame), its
  program running as at 1x, at about 2.5 times the time *(seen, not
  traced)*.
- **What the GPU drew** is Reluva's own design. `common.unit.direct3d`'s
  *drawn mark*, at 1x and 2x, clears a target, draws a triangle, blits a
  system-memory surface onto part of it and the target onto the primary:
  the triangle's and the clear's pixels are the 3D's, the copy's and
  those past the target's the processor's; a triangle over the copy makes
  them the 3D's again; without `markDrawn` the frame has no marks. With a
  copy from the processor's pixels marked as the 3D's, it fails at both.
  LEGO Island with `reluva-tool legoisland run -gpu -set
  edge_smoothing=morphological -shots`, which writes each frame's marks
  beside it: in the Information Center the bitmap behind is the
  processor's and the Infomaniac and the other figures the 3D's, in boxes
  about them; on the island, every pixel the 3D's *(seen, not traced)*.
  In the launcher's window there, the backdrop's pixels were the same
  as with the marks all made the processor's, and 7,393 of them changed
  with the marks all made the 3D's *(seen, not traced)*.
- **Frames at their detail** are Reluva's own design.
  `common.unit.direct3d`'s *frames at their detail* draws the same edge at
  2x onto a target, blits it onto the primary, and reads the frame: the
  edge pixel's left samples white, its right ones black, its pixel their
  mean, a pixel past the copy a block of its own; a gamma ramp set goes
  with the frame and isn't on its pixels. A pixel the program then writes
  on the primary is a block of its value. Without `presentDetail` the
  frame has no samples and the ramp on its pixels, as before. With
  `copied` doing nothing, it fails. LEGO Island in its window at 2x on
  lavapipe showed its Information Center's minifigure with finer edges
  than at 1x *(seen, not traced)*.
- **The game's own anti-aliasing**: the caps bit, the render states and
  their values, the multisample types, the DISCARD rule and
  `D3DSURFACE_DESC`'s MultiSampleType are DirectX 7's and 8's SDK
  headers and documentation *(published)*; answering them with
  supersampling is Reluva's choice. `common.unit.direct3d`'s *the game's
  anti-aliasing* reads the caps with it and without, and draws an edge at
  ANTIALIAS NONE, SORTINDEPENDENT and SORTDEPENDENT: half grey at its
  pixel with both on, whole without, and none with it refused.
  `common.unit.direct3d8`'s *multisampling* checks the types offered and
  refused, the back buffer's and a render target's types in `GetDesc`,
  an edge smoothed until MULTISAMPLEANTIALIAS goes off, and FLIP refused.
  With either request ignored, the tests fail.
- **Texture detail** is Reluva's own, after the Graphics page's rows
  for the renderer. `common.unit.direct3d8`'s *texture detail*, on one
  thread and with the GPU: a texture of 4 levels at half its size draws
  its second; a bias of 1 the third, of -1 the first; trilinear with
  0.5 half of the second and the third (0x007f7f), with -0.25 three
  quarters of the first's way to the second; a nearest-texel one and
  one without a mip filter don't move. A floor whose far edge is four
  times as far (its 1/w a quarter, so it's a quarter as wide) goes from
  level 0 at the top through 1 to 2 with the GPU, each pixel its own;
  on the processor one triangle is one colour from its top to near its
  bottom. `common.unit.opengl`'s *textures* draw OpenGL's
  `LINEAR_MIPMAP_NEAREST` with a bias and trilinear alike. With the
  processor's blend or the GPU's own levels left out, they fail.
  The UT2003 demo, played to its match with `-set
  texture_filtering=trilinear`, set up 68.6 million texture stages, 95%
  of them mipmapped and smoothed, and blended 58% *(seen, not traced)*;
  its scenes, kept by the host's time, can't be compared with a run
  without it pixel for pixel.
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
- **Additional swap chains, `ProcessVertices` and user clip planes** are
  from Microsoft's published Direct3D 9 pages
  (`IDirect3DDevice9::CreateAdditionalSwapChain`, `ProcessVertices` and
  `SetClipPlane`, `D3DPRESENT_PARAMETERS`), taken to be Direct3D 8's,
  whose methods have the same arguments but for `ProcessVertices`'s
  declaration *(inferred)*; and the DirectX 8 SDK's `d3d8.h` for
  `IDirect3DSwapChain8`'s methods and its IID,
  `{928c088b-76b9-4c6b-a536-a590853876cd}`. `D3DPV_DONOTCOPYDATA` (1) was
  checked in Microsoft's Win32 metadata (`Direct3D9`, in
  `microsoft/windows-rs`); `D3DRS_CLIPPING` (136) and
  `D3DRS_CLIPPLANEENABLE` (152) are the numbers the device has for
  Direct3D 7's states of the same names. `common.unit.direct3d8_gaps`
  checks them. No game has used them yet.
- **Vertex blending** is from Microsoft's published Direct3D 9 pages
  *Geometry Blending*, *Indexed Vertex Blending*, *Using Indexed Vertex
  Blending*, `D3DVERTEXBLENDFLAGS`, `D3DRENDERSTATETYPE`, `D3DFVF` and
  `D3DCAPS9`, whose numbers (`VERTEXBLEND` 151,
  `INDEXEDVERTEXBLENDENABLE` 167, `TWEENFACTOR` 170, `D3DVBF_` 0 to 3,
  255 and 256, `D3DTS_WORLD` 256 to `WORLD3` 259, `XYZB1` to `XYZB5` 6
  to 14, `LASTBETA_UBYTE4` 0x1000, `LASTBETA_D3DCOLOR` 0x8000,
  `D3DDECLUSAGE_BLENDWEIGHT` 1 and `BLENDINDICES` 2) were checked in
  Microsoft's Win32 metadata (`d3d9types`, in `microsoft/windows-rs`);
  Direct3D 8's are the same, as Windows CE .NET 4.2's Direct3D 8 pages
  (`D3DTS_WORLDn`) agree. Direct3D 7's weren't checked against a
  published copy: `D3DRENDERSTATE_VERTEXBLEND` 151 and `D3DVBLEND_` 0 to
  3 are taken to be Direct3D 8's, as the render states the two share are
  numbered alike *(inferred)*; `wMaxVertexBlendMatrices` at byte 214 is the
  word between `wMaxUserClipPlanes` (212) and `dwVertexProcessingCaps`
  (216) *(inferred)*; and `D3DTRANSFORMSTATE_WORLD1` to `WORLD3` as 4 to
  6 is guessed, as no program has set them yet *(guessed)*.
- **Where the facts come from:** the DirectX 7 documentation, and the SDK
  headers for interfaces, method orders and IIDs; for Direct3D 1 and 2,
  the DirectX 5 documentation and SDK headers (`directx/d3d5.cpp`). For
  Direct3D 3, stencil, the texture operations and bump mapping, the SDK's
  `d3d.h`, `d3dtypes.h` and `d3dcaps.h`. For compressed blocks, Microsoft's
  Direct3D 9 pages "Opaque and 1-Bit Alpha Textures" and "Compressed
  Texture Formats". For DirectInput 8, Microsoft's published reference
  (`DirectInput8Create`, `IDirectInput8`, `DIDEVICEOBJECTDATA`; for
  controllers `SetProperty`, `EnumObjects`, `Poll`, `DIJOYSTATE`) and the
  Windows SDK's `dinput.h` for its method orders, GUIDs, types and
  structures.

- `common.unit.directx6` (`tests/common/directx6.cpp`) draws through
  `IDirect3D3`: stencilled rectangles, each new texture operation, the
  viewport's volume, a square lit by a viewport's light, and vertices by
  each way of giving them. Decoded blocks are checked against values worked
  out by hand. A scene of 36 random triangles, stencilled, blended, in two
  stages, compressed and bump mapped, is the same on one thread and on
  several, and on the GPU at most a 565 step apart (on Mesa's software
  Vulkan, the same to the pixel).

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

- `common.unit.directdraw` (`tests/common/directdraw.cpp`) checks surfaces
  listed, duplicated, clipped, in the program's memory and with its data,
  the answers about overlays and mode tests, clip planes, and picking;
  and 8-bit surfaces: the Ramp device's shades, highlight and textures,
  the RGB one's colours, the entries left alone, and which devices are
  listed.

- `testInputObjects` checks the objects listed, and what neither device has.
- `testInput` checks DirectInput's mouse (its state, its movement since
  the last read, its buffer) and keyboard. `testInput8` checks
  DirectInput 8's: both ways to make it, the versions and interfaces
  refused, the devices listed by class and type, the Unicode names, a
  buffer of 20-byte records and a key. `testInputGamepads` checks the
  controllers: listed in both versions, their objects, a data format with
  objects they lack, ranges, dead zones and saturation, the buffer, and
  one unplugged. No game has run on DirectInput 8 or the controllers yet.
- **Confidence:** published unless marked. Inferred, with no game or
  original run to check them against:
  - attenuation before Direct3D 7, from Microsoft's note in its
    `D3DLIGHT7` page that an att1 of 1 alone falls evenly to nothing at
    the range;
  - vertices with normals staying unlit when no light material is set;
  - a parallel point light as a directional one, from the light to the
    object's origin;
  - DXT mixes rounded to the nearest;
  - `StartModeTest` and `EvaluateMode` answering that the test is finished;
  - a pick record's offset counted from the buffer's start.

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
