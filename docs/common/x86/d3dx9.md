# D3DX9

## What it is

`src/emulation/x86/directx/d3dx9.{h,cpp}` (`x86::D3dx9`): a stand-in for
D3DX9, Direct3D 9's utility library, which a program finds as
`d3dx9_NN.dll`, one DLL for each DirectX SDK it was built with (NN, the
SDK's `D3DX_SDK_VERSION`). For programs run in the
[x86 emulator](README.md); a host adds it with the version its program
imports.

## What Reluva supports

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
- **Not stood in for:** what needs a device (textures made or filled,
  filtered, loaded or saved; effects; fonts, sprites, meshes) and the
  rest of the library. A program that imports one stops there.

## Sources and checks

- **Where the facts come from:** Microsoft's documentation of each
  function (D3dx9math.h, D3dx9tex.h, D3dx9core.h), of `D3DXIMAGE_INFO`,
  `D3DXIMAGE_FILEFORMAT`, `D3DRESOURCETYPE`, `D3DFORMAT` and
  `D3DVIEWPORT9`; the matrices' forms are those the documentation of
  each gives. No D3DX code was read or run.
- **How it was checked:** `tests/common/d3dx9.cpp` (`common.unit.d3dx9`):
  the version check for the DLL's number and another's, the mute, each
  matrix function on matrices with known results (a product into its
  own input, an inverse and its determinant, a singular matrix), a point
  projected, and the information of DDS cube and volume files and TGAs
  written by the test, and of data that's neither. Each check was broken
  once to see it fail.
- **Confidence:** published unless marked.

## Used by

- **`stlegacy`**: Star Trek: Legacy's `d3dx9_27.dll`
  ([running.md](../../engines/stlegacy/systems/running.md#what-the-program-calls)).
