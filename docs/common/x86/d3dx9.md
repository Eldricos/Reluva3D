# D3DX9

## What it is

`src/emulation/x86/directx/d3dx9.{h,cpp}` (`x86::D3dx9`), with
`d3dx9_texture.cpp`, `d3dx9_effect.cpp` and the effect reader
`effect_text.{h,cpp}`: a stand-in for D3DX9, Direct3D 9's utility
library, which a program finds as `d3dx9_NN.dll`, one DLL for each
DirectX SDK it was built with (NN, the SDK's `D3DX_SDK_VERSION`). For
programs run in the [x86 emulator](README.md); a host adds it with the
version its program imports, and the [Direct3D 9](direct3d9.md) stand-in
its effects tell of what they do.

## What Reluva supports

### Maths and the version

The functions that need no Direct3D 9 device:

| Function | What it does |
|---|---|
| `D3DXCheckVersion` (D3DSDKVersion, D3DXSDKVersion) | TRUE when they're 32 (`D3D_SDK_VERSION`, Direct3D 9.0c's) and the DLL's own number, else FALSE |
| `D3DXDebugMute` (mute) | Keeps the setting and gives back the last; only the debug DLL says anything to mute |
| `D3DXMatrixMultiply` (out, m1, m2) | m1 × m2, a row of m1 by a column of m2 |
| `D3DXMatrixTranspose` (out, m) | |
| `D3DXMatrixInverse` (out, determinant, m) | The inverse, by its cofactors over the determinant, which is written if asked for; NULL, and `out` left, when that is 0 |
| `D3DXMatrixLookAtLH` (out, eye, at, up) | z the unit vector from eye to at, x the unit `up × z`, y `z × x`; the rows x, y and z by columns, then minus each's dot with eye |
| `D3DXMatrixOrthoLH` (out, w, h, zn, zf) | 2/w, 2/h, 1/(zf − zn), and zn/(zn − zf) in the fourth row |
| `D3DXMatrixPerspectiveLH` (out, w, h, zn, zf) | 2·zn/w, 2·zn/h, zf/(zf − zn) with 1 below it, and zn·zf/(zn − zf) |
| `D3DXMatrixPerspectiveFovLH` (out, fovY, aspect, zn, zf) | y's scale cot(fovY/2), x's that over aspect, then as `PerspectiveLH` |
| `D3DXVec3Project` (out, v, viewport, projection, view, world) | v through world, view and projection, over its w, then onto the `D3DVIEWPORT9`: X + (1 + x)·Width/2, Y + (1 − y)·Height/2, MinZ + z·(MaxZ − MinZ) |
| `D3DXGetImageInfoFromFileInMemory` (data, size, info) | A DDS or TGA file's `D3DXIMAGE_INFO`: its size, depth, levels, `D3DFORMAT`, resource type and file format |

- Each matrix function returns its `out`, which may be one of its
  inputs. Arithmetic is in single precision, in the order the table
  gives; whether D3DX's own gives the same last bits isn't known.
- A matrix `D3DXVec3Project` isn't given is taken as the identity, and
  without a viewport the point is left as projected *(inferred)*: the
  documentation doesn't say they may be NULL.
- **Image information:** DDS files by the [DDS reader](../graphics/dds.md):
  their FourCC, or the format their masks name (A8R8G8B8, X8R8G8B8,
  A8B8G8R8, X8B8G8R8, R8G8B8, R5G6B5, X1R5G5B5, A1R5G5B5, A4R4G4B4,
  X4R4G4B4, L8, A8L8, A8); a texture, cube texture or volume texture.
  TGAs from their header: 32 bits A8R8G8B8 (X8R8G8B8 with no alpha
  bits), 24 R8G8B8, 16 A1R5G5B5 or X1R5G5B5, grey L8, colour-mapped P8
  *(inferred)*: the documentation gives no table of them.
  `D3DXERR_INVALIDDATA` for any other file, BMP, JPEG and PNG among them;
  `D3DERR_INVALIDCALL` for no data.

### Textures

| Function | What it does |
|---|---|
| `D3DXCreateTextureFromFileInMemory` (device, data, size, out), and its cube and volume forms | As `...Ex` with D3DX's defaults: sizes and levels `D3DX_DEFAULT`, no usage, the file's format, the managed pool |
| `D3DXCreateTextureFromFileInMemoryEx` (device, data, size, width, height, levels, usage, format, pool, filter, mip filter, colour key, info, palette, out) | A DDS or TGA file as a texture the device makes |
| `D3DXCreateCubeTexture` (device, size, levels, usage, format, pool, out), `D3DXCreateVolumeTexture` (device, w, h, d, levels, usage, format, pool, out) | The device's, a count of levels of `D3DX_DEFAULT` the full chain |
| `D3DXFillTexture`, `D3DXFillCubeTexture`, `D3DXFillVolumeTexture` (texture, function, data) | The program's function called for every texel of every level, then the texels written in the level's format |
| `D3DXFilterTexture` (texture, palette, level, filter) | Each level below `level` (`D3DX_DEFAULT` the first) made from the one above it, on every face |
| `D3DXSaveTextureToFileA` (path, format, texture, palette) | A DDS file of the texture's levels as they are, faces and slices too |

- Textures are made, locked and unlocked through the device's and the
  texture's own vtables, so any device does, not only Reluva's.
- **From a file:** a size of 0 or `D3DX_DEFAULT` is the file's rounded up
  to a power of two, `D3DX_DEFAULT_NONPOW2` and `D3DX_FROM_FILE` the
  file's; levels of 0 or `D3DX_DEFAULT` the full chain, `D3DX_FROM_FILE`
  the file's; an unknown format the file's, but for R8G8B8, made
  X8R8G8B8, and P8, made A8R8G8B8, which cards of the time don't have
  as textures *(as the documentation says D3DX picks a format the
  device has; which it picks isn't known)*. A level of the file's
  format and size is copied as it is, row by row into the level's pitch;
  any other is decoded and written, sized to the level by taking the
  nearest texel, and levels the file hasn't are made by the box filter.
  The colour key, if one is given, is made transparent black. A cube
  file's missing faces are black. The image's information is written as
  `D3DXGetImageInfoFromFileInMemory` gives it. TGAs: true colour and
  grey, plain or run-length, either way up; colour-mapped ones aren't
  read. A file that isn't of the texture's kind (a picture for a cube)
  is `D3DXERR_INVALIDDATA`; a picture makes a volume of one slice.
- **The box filter** is every filter here: each texel the mean of the 2
  × 2 (× 2 for a volume) above it, a side of 1 staying 1. D3DX's own
  filters (`D3DX_FILTER_TRIANGLE`, its default, among them) and dither
  aren't copied: what they give isn't documented to the bit.
- **Fills:** a 2D or volume texel's coordinate is its centre (x + 0.5) /
  width, likewise y and z, and its size 1 / width and so on. A cube's
  texel is a direction, its face's (s, t) from −1 to 1 laid out as
  Direct3D's cube maps are (+X: (1, −t, −s), −X: (−1, −t, s), +Y: (s, 1,
  t), −Y: (s, −1, −t), +Z: (s, −t, 1), −Z: (−s, −t, −1)), not made unit
  length, its size (2 / edge, 2 / edge, 0) *(the size and the length
  are guesses: the documentation doesn't say)*. The colour out starts
  at 0 for each texel.
- **Texel formats** read and written: A8R8G8B8, X8R8G8B8, A8B8G8R8,
  X8B8G8R8, R8G8B8, R5G6B5, X1R5G5B5, A1R5G5B5, A4R4G4B4, X4R4G4B4, A8,
  L8, A8L8, R32F, G32R32F, A32B32G32R32F, and DXT1 to DXT5. Channels are
  rounded to the nearest step; luminance is made from colour by Rec.
  709's weights, D3DX's not being known *(guessed)*; the channels a float format
  hasn't read as 1. DXT blocks are made by Reluva's own encoder: the
  block's two furthest colours as its ends and each texel the nearest of
  the four (DXT1 the three and transparent, when any texel's alpha is
  under half), DXT3's alpha in 4 bits, DXT5's between the block's least
  and most. It isn't D3DX's, whose blocks will differ.
- **Saving** is to DDS only (`D3DXIFF_DDS`); another format is
  `D3DERR_INVALIDCALL`, said in the log. The file is written through the
  process's files (`Win32Process::openFile`), so where a host puts what
  a program writes.

### Effects

`D3DXCreateEffect` (device, data, size, defines, include, flags, pool,
out, errors) reads an effect's **text** (`.fx`, HLSL with techniques):

- **The preprocessor** is C's: comments, lines joined by a backslash,
  `#define` with and without arguments (`#` and `##` too), `#undef`,
  `#if` (C's arithmetic and `defined`), `#ifdef`, `#ifndef`, `#elif`,
  `#else`, `#endif`, `#error`, and `#include` through the program's
  `ID3DXInclude` (its `Open` with the file's name, then its `Close`),
  the macros given (`D3DXMACRO`s) defined first. `#pragma` and `#line`
  are dropped.
- **What's read** are the declarations the effect's interface asks
  about: each global variable that isn't `static` is a parameter, with
  its type (scalars, vectors, matrices, `row_major` ones, strings,
  textures, samplers, structs, arrays sized by a number or a `static
  const int`), semantic, annotations and starting value, as numbers,
  `true` and `false` in braces or a constructor (an expression, as `1 /
  512`, is left 0); a sampler's `sampler_state` and a pass's states as
  their text; techniques and passes with their annotations, and the
  profiles their `compile` states name. Functions are counted and
  skipped: **no shader is compiled.** A compiled effect's binary isn't
  read.
- Text that isn't read fails with `E_FAIL`, and `errors` gets an
  `ID3DXBuffer` saying where (the line and the word).

The `ID3DXEffect` (D3DX_SDK 27's, `{f6ceb4b3-4e4c-40dd-b883-8d8de5ea0cd5}`)
answers:

- **Descriptions:** `GetDesc`, `GetParameterDesc`, `GetTechniqueDesc`,
  `GetPassDesc` (no shader code: NULL), with names in the process's
  memory.
- **Handles:** `GetParameter`, `...ByName` (paths such as `light.colour`
  and `lights[2]`), `...BySemantic` (ignoring case),
  `GetParameterElement`, `GetTechnique`, `...ByName`, `GetPass`,
  `...ByName`, `GetAnnotation`, `...ByName`; a handle is an address in a
  block of the effect's, and a name is taken where a handle is, as
  D3DX's documentation says. Functions have no handles (NULL), and no
  descriptions.
- **Values:** `Set` and `Get` `Value`, `Bool`, `Int`, `Float` and their
  arrays, `Vector`, `Matrix`, their arrays and transposes and pointer
  arrays, `String`, `Texture`, `RawValue`; converted between bool, int
  and float as the parameter's type is (a float made an int is cut
  toward 0 *(inferred)*), a vector or matrix filling as many components
  as the parameter has, by rows. `GetTexture` adds a reference; the
  effect holds none on the textures it's given, nor on its device, which
  D3DX's may *(inferred)*: no program found relies on it.
  `GetVertexShader` and `GetPixelShader` give NULL.
- **Techniques:** `SetTechnique`, `GetCurrentTechnique`,
  `ValidateTechnique` and `FindNextValidTechnique`, which pass a
  technique whose passes' profiles are all of shader model 3 or below,
  as the device's caps are; `IsParameterUsed` TRUE for every parameter,
  as nothing is compiled to tell.
- **Drawing:** `Begin` (the passes' count), `BeginPass`,
  `CommitChanges`, `EndPass` and `End` check their order and are
  recorded on the device by the effect's number, technique and pass
  (`effect 3: Render.P0`). No state, shader or texture is set on the
  device for a pass: a renderer reading the frame finds the pass by its
  names.
- `GetPool` (none), `GetDevice`, `OnLostDevice`, `OnResetDevice`,
  `SetStateManager` and `GetStateManager` (kept, never called).
- **Not stood in for:** parameter blocks and `CloneEffect`, which give
  `E_NOTIMPL` (`EndParameterBlock` a NULL handle) and say so in the log; and the rest of the library (fonts,
  sprites, meshes, other ways to make textures and effects). A program
  that imports one stops there.

## Sources and checks

- **Where the facts come from:** Microsoft's documentation of each
  function (D3dx9math.h, D3dx9tex.h, D3dx9core.h, D3dx9effect.h), of
  `D3DXIMAGE_INFO`, `D3DXIMAGE_FILEFORMAT`, `D3DRESOURCETYPE`,
  `D3DFORMAT`, `D3DVIEWPORT9`, `D3DXMACRO`, `ID3DXInclude`,
  `D3DXEFFECT_DESC`, `D3DXPARAMETER_DESC`, `D3DXTECHNIQUE_DESC` and
  `D3DXPASS_DESC`, and of HLSL's and the effect format's syntax
  (variables, annotations, techniques and passes, sampler states); the
  matrices' forms are those the documentation of each gives.
  `ID3DXEffect`'s method order and IIDs are mingw-w64's
  `d3dx9effect.h`'s, a published header; `ID3DXBuffer`'s IID
  (`{8ba5fb08-5195-40e2-ac58-0d989c3a0102}`) is `d3dx9core.h`'s. No D3DX
  code was read or run, and the game's own `d3dx9_27.dll` was looked at
  only for its exports.
- **How it was checked:** `tests/common/d3dx9.cpp` (`common.unit.d3dx9`):
  the version check for the DLL's number and another's, the mute, each
  matrix function on matrices with known results (a product into its
  own input, an inverse and its determinant, a singular matrix), a point
  projected, and the information of DDS cube and volume files and TGAs
  written by the test, and of data that's neither; on Direct3D 9's
  recording device, textures from DDS files (a full chain made by the box
  filter, DXT5's levels as the file has them), a TGA rounded up to a
  power of two or kept, a cube from its faces, and files of the wrong
  kind; fills of a 2D texture, a cube (its faces' directions) and a
  volume, a fill of DXT5 read back near what was asked, a filter's
  levels, and a texture saved and read back as DDS; and an effect written
  by the test, with an include through the program's `ID3DXInclude` and
  a macro given: its description, parameters by name, semantic and
  path, values set and read back (a matrix and its transpose, an int set
  by a float, vectors, a struct's member), a texture and an annotation's
  string, techniques validated, found and begun, their passes recorded
  on the device, and text that isn't an effect, with its error.
  `tests/common/effect_text.cpp` (`common.unit.effect_text`) checks the
  reader on text of its own: macros, conditions, includes, comments and
  `#error`; every kind of declaration above; and where it fails. Each
  check was broken once to see it fail. Star Trek: Legacy's 36 effects
  (31 in `Shaders/`, 5 in `Shaders/PostProcess/`) are all read, in each
  of its releases ([graphics.md](../../engines/stlegacy/research/graphics.md#effects)).
- **Confidence:** published unless marked; filters and DXT blocks Reluva's own.

## Used by

- **`stlegacy`**: Star Trek: Legacy's `d3dx9_27.dll`
  ([running.md](../../engines/stlegacy/systems/running.md#what-the-program-calls)).
