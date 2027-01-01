# DirectX files: `d3dxof.dll`

## What it is

DirectX's own reader of [`.x` model files](../x-files.md), for programs that
don't use Retained Mode or D3DX: a file's objects one at a time, each as the
structure its template describes. `src/emulation/x86/directx/dxfile.cpp`
(`DirectXFiles`) stands in for it, over `xfile::read` and `xfile::layOut`.

It was installed with DirectX, but a host asks for it
(`MediaLibraries::Machine::directXFiles`), as its interfaces take room in the
program's memory, which would move what other programs have in their tests'
records.

## What Reluva supports

- **`DirectXFileCreate`** and `IDirectXFile`: `RegisterTemplates`, and
  `CreateEnumObject` from a file or from memory.
- **`IDirectXFileEnumObject`**, whole: the next object, and one by its name or
  its identifier, in another or not.
- **`IDirectXFileData`:** `GetName`, `GetId`, `GetType`, `GetData` (all its
  members or one by name) and `GetNextObject`.
- **`IDirectXFileDataReference`**, whole.

Missing: writing files (`CreateSaveObject` and the `Add` methods), which ends
the run naming the method; files from a resource, a stream or a URL, which
aren't found; `IDirectXFileBinary`, whose objects are read as data.

## How it works

- **Templates** are those the program registers, then the file's own. One
  with a name already taken is passed over *(guessed)*. An object whose
  template isn't known has no type and no data.
- **`GetData`** gives the members one after another, with nothing between,
  as C lays them out: `WORD` in 2 bytes, `DWORD` and `FLOAT` in 4, `DOUBLE`
  in 8, an array's elements in a row, another template's members in place,
  and for a string the address of its text. It's the object's own memory,
  there until the object is released *(from the code: Galaxy Angel copies
  from it, and frees nothing)*.
- **`GetName`** with no buffer gives the length, its final zero counted;
  0 for an object with no name *(from the code: Galaxy Angel makes a buffer
  of that length, and takes 0 for no name)*.
- **Errors:** the numbers are the SDK header's as remembered, with nothing at
  hand to check them against *(guessed)*. The programs seen look only at
  whether a call failed.

## Sources and checks

- **Where the facts come from:** Microsoft's Direct3D 9 pages on
  [the interfaces](https://learn.microsoft.com/en-us/windows/win32/direct3d9/dx9-graphics-reference-x-file-interfaces)
  and [templates' data types](https://learn.microsoft.com/en-us/windows/win32/direct3d9/dx9-graphics-reference-x-file-textencoding-templates);
  how Galaxy Angel's `Iks3DGrp.dll` calls it (0x1000dbcb, and its loaders at
  0x1000dd00, 0x1000f8a0 and 0x1001bc40).
- **How it was checked:** `common.unit.dxfile`, on files made for it. Galaxy
  Angel's ships come out whole, with their textures.
- **Confidence:** published unless marked.

## Used by

- [Galaxy Angel](../../engines/ikusa/games/galaxyangel/systems/running.md),
  for its battles' models.
