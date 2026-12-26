# Direct3D 9

## What it is

`src/emulation/x86/directx/d3d9.{h,cpp}` (`x86::Direct3d9`), with
`d3d9_objects.h`, `d3d9_device.cpp` and `d3d9_resource.cpp`: a stand-in
for `d3d9.dll`, Direct3D 9.0c, as a **recording device**. It answers as
one capable card of 2006 would, keeps every resource's memory so that a
program's locks get real pitches, and records each frame's calls for a
renderer or a test to read. It draws nothing. For programs run in the
[x86 emulator](README.md); a host makes one beside its process, and
gives it to [D3DX9](d3dx9.md) so that effects can say what they do.

## What Reluva supports

### The DLL

| Export | What it does |
|---|---|
| `Direct3DCreate9` (SDKVersion) | An `IDirect3D9` for 32 (`D3D_SDK_VERSION`, 9.0c's); NULL for any other |
| `D3DPERF_BeginEvent`, `D3DPERF_EndEvent`, `D3DPERF_SetMarker`, `D3DPERF_SetRegion`, `D3DPERF_QueryRepeatFrame`, `D3DPERF_SetOptions`, `D3DPERF_GetStatus` | PIX's markers, with no PIX to see them: BeginEvent gives 0 and EndEvent −1 (no events open), the rest nothing |

`LoadLibrary` finds it by its name, or by a path in the system folder
(`C:\WINDOWS\SYSTEM\d3d9.dll`, the folder `GetSystemDirectory` gives, or
`C:\WINDOWS\system32\`), as for every stand-in
([windows.md](windows.md#what-reluva-supports)).

### `IDirect3D9`: the adapter

One adapter, a hardware device (`D3DDEVTYPE_HAL`); the reference and
software rasterizers aren't there (`D3DERR_NOTAVAILABLE`).

- **Modes:** 640 × 480, 800 × 600, 1024 × 768, 1152 × 864, 1280 × 720,
  1280 × 960, 1280 × 1024 and 1600 × 1200, and the desktop's if it isn't
  one of them; each at 60 Hz, in X8R8G8B8 and R5G6B5. The desktop is the
  process's `screenWidth`, `screenHeight` and `screenBits`.
- **Identifier:** driver `reluva.dll`, "Reluva Direct3D 9 recording
  device", `\\.\DISPLAY1`, version 6.14.0.1, vendor and device 0, a GUID
  of its own, WHQL-certified when asked.
- **Formats:** displays and back buffers X8R8G8B8 (A8R8G8B8 on it),
  R5G6B5 and X1R5G5B5 (A1R5G5B5 on it), windowed only in the desktop's;
  depth buffers D16, D24S8 and D24X8, any to any colour format; textures,
  cubes and volumes in the 16- and 32-bit RGB formats (A8B8G8R8 and
  A2R10G10B10 among them), G16R16, A16B16G16R16, A8, L8, A8L8, L16, the
  bump formats V8U8, X8L8V8U8, Q8W8V8U8 and V16U16, DXT1 to DXT5, and
  the 16- and 32-bit float formats; render targets in the 16- and 32-bit
  RGB formats, G16R16, A16B16G16R16 and the floats; YUY2 and UYVY as
  plain surfaces only. R8G8B8, R3G3B2, A8R3G3B2, A2B10G10R10, X8B8G8R8,
  A8P8, P8, A4L4, L6V5U5, A2W10V10U10, Q16W16V16U16 and CxV8U8 aren't,
  as on the cards of the time *(inferred)*. Multisampling: none,
  `NONMASKABLE` with 4 levels, 2 and 4 samples.
- **Caps** (`D3DCAPS9`), as a GeForce 7-class card's: shader model 3
  (vertex and pixel shaders 3.0, 256 vertex constants, `PS20Caps` and
  `VS20Caps` at their most), 8 texture stages and simultaneous textures,
  4096 × 4096 textures, 512 a volume's side, anisotropy to 16, 16
  streams, 4 render targets, 8 lights, 6 clip planes, hardware transform
  and lighting on a pure device, managed and dynamic textures and
  mipmaps made for them, every blend, compare and stencil operation, and
  `StretchRect` from textures. The values the programs that use it check
  are picked to pass, where the program's code shows the check:

  | Field | Value | Star Trek: Legacy reads it |
  |---|---|---|
  | `Caps2` `D3DCAPS2_DYNAMICTEXTURES` | set | at 0x45b61f, for `D3DUSAGE_DYNAMIC` textures in the default pool rather than managed ones |
  | `RasterCaps` `D3DPRASTERCAPS_ANISOTROPY` | set | at 0x5660ac |
  | `MaxSimultaneousTextures` | 8 | at 0x56609e: the samplers given `MAXANISOTROPY`, at most 5 |
  | `MaxAnisotropy` | 16 | at 0x5660a5, the value those samplers get |
  | shader versions | 3.0 | not read: each technique is tried with `ID3DXEffect::ValidateTechnique` (0x568b9d), which passes any profile to 3.0 |

  Its enumeration's acceptance callback (called at 0x66d1ec) wasn't
  traced, so which fields it reads isn't known; the device is accepted
  *(confirmed)*.

`CreateDevice` takes a window or a full screen, needs one of software,
hardware or mixed vertex processing, writes the presentation parameters
back as made (a windowed size of 0 the window's client area, an unknown
format the desktop's), and makes the back buffers and the automatic depth
buffer. As Direct3D does, the x87 FPU is set to single precision unless
`D3DCREATE_FPU_PRESERVE` is given. Full screen, the process's display
takes the back buffers' mode, and the device's window (the presentation
parameters', else the focus window) is moved to the display's corner at
its size, as DirectDraw's exclusive mode does, unless
`D3DCREATE_NOWINDOWCHANGES` is given: that flag is documented as keeping
Direct3D from changing the window, so without it Direct3D does
*(inferred)*. A program that reads its pointer in the window's client
area needs it: Star Trek: Legacy's window is made 648 by 507 and the
device 1024 by 768, and its mouse takes no point outside the client area
(0x4cd379).

### `IDirect3DDevice9`: the device

- **Resources:** textures, cube and volume textures, render targets,
  depth buffers, plain surfaces, vertex and index buffers, in the
  process's memory. A level of 0 is the full chain; `AUTOGENMIPMAP` keeps
  one level. A row's pitch is its bytes rounded up to 4; DXT's a row of
  4 × 4 blocks (8 bytes each for DXT1, 16 for the rest), a level smaller
  than a block one block; a volume's slice its rows. Locks give the
  level's memory at the rectangle's or box's corner; a level can't be
  locked twice. A buffer's lock is its memory at the offset. A texture's
  surfaces and volumes are its levels' own memory.
- **State** (render, sampler and stage states, transforms, viewport,
  material, lights, clip planes, textures, streams, indices,
  declarations, shaders and their constants, scissor) is kept and read
  back; render states start at the documented defaults. State blocks
  capture all of it, recorded or made, and put it back.
- **Shaders and declarations** keep their tokens and elements, given
  back by `GetFunction` and `GetDeclaration`. Shaders aren't run.
- **Queries:** events, occlusion, timestamps and their frequency; each
  is done at once: an event TRUE, no pixels drawn, a time that doesn't
  move at 1 GHz.
- **Draws** need a scene (`BeginScene`); outside one they fail, as
  Direct3D's do. Nothing is drawn.
- **What's recorded:** each call that sets something, draws, clears,
  begins or ends, copies or presents (`Set*`, `Draw*`, `Clear`, `Begin*`,
  `End*`, `Present`, `LightEnable`, `MultiplyTransform`, `StretchRect`,
  `ColorFill`, `Update*`, `Reset`), by its name and argument words, and
  with what its pointers point to where that says more: a matrix, a
  viewport, a material, a light, a clip plane, a scissor rectangle,
  rectangles cleared, shader constants, and the vertices and indices of
  a `DrawPrimitiveUP` or `DrawIndexedPrimitiveUP`. A frame is the calls
  from one `Present` to the next, with its draws, primitives and clears
  counted. `Direct3d9::frame` is the one being recorded,
  `Direct3d9::lastFrame` the last presented, `presented` is called with
  each, and `totals` counts frames, draws and every object made. D3DX9's
  effects add their `Begin`, `BeginPass`, `CommitChanges`, `EndPass` and
  `End` (`Direct3d9::record`).
- **Gets** that give back a state, the device's caps, display mode,
  creation parameters, swap chain, back buffers, raster status (never in
  the blank), gamma ramp, and 256 MiB of texture memory.

**Not stood in for**, ending the run naming them as any stand-in does:
`CreateAdditionalSwapChain`, `ProcessVertices`, the patches
(`DrawRectPatch`, `DrawTriPatch`, `DeletePatch`), `GetPaletteEntries`,
`GetCurrentTexturePalette`, and a surface's `GetDC` and `ReleaseDC`. No
program found calls them.

## How it works

- `d3d9.cpp`: the DLL's exports, the interfaces' tables, the formats'
  sizes, the caps, and `IDirect3D9`. `d3d9_device.cpp`: the device, its
  state and what it records. `d3d9_resource.cpp`: surfaces, volumes,
  textures, buffers, swap chains, and the small objects a device makes
  (declarations, shaders, state blocks, queries).
- Every object is a `ComObject` on a `ComHost` of the DLL's own, so a
  program's pointers reach them by their vtables (`IDirect3DDevice9`'s
  119 methods, in `d3d9.h`'s order).
- Memory is the process's (`Win32Process::memory`), freed when the
  program releases the resource for the last time.

## Sources and checks

- **Where the facts come from:** Microsoft's DirectX 9 SDK documentation
  of each interface, method, structure (`D3DCAPS9`, `D3DPRESENT_PARAMETERS`,
  `D3DADAPTER_IDENTIFIER9`, `D3DSURFACE_DESC`, `D3DLOCKED_RECT`, ...) and
  default render state; the methods' order and the interfaces' IIDs from
  mingw-w64's `d3d9.h`, a published header. What Star Trek: Legacy asks
  for is from its own code (`reluva-tool pe-disasm`, the addresses above)
  and from running it. No Direct3D code was read or run.
- **How it was checked:** `tests/common/direct3d9.cpp`
  (`common.unit.direct3d9`), calling it as a program does: `LoadLibraryW`
  by the system folder's path, `system32`'s and the name, and not by
  another folder's; the adapter's count, identifier, modes, formats and
  caps; a device's textures, cubes and volumes with their levels'
  pitches, a rectangle's lock, surfaces sharing their texture's memory,
  buffers' locks and descriptions, the back and depth buffers; draws
  outside a scene refused; a frame's calls recorded with a matrix and
  vertices, and counted at `Present`; a state block put back; a query
  answered; a full-screen device's window covering the display, and
  left alone with `NOWINDOWCHANGES`. Each check was broken once to see
  it fail. Star Trek: Legacy
  1.0, 1.1 and 1.2 make their device on it and draw their movies and
  main menu (`reluva-tool stlegacy start`).
- **Confidence:** published for what each method does; the card's answers Reluva's own.

## Used by

- **`stlegacy`**: Star Trek: Legacy's device
  ([running.md](../../engines/stlegacy/systems/running.md#direct3d-9)).
