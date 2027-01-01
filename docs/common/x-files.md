# DirectX model files (`.x`)

## What it is

The files DirectX 2 to 9 keep models, frames and animations in. Read by
`src/common/x_file.cpp` (`xfile::read`) into a tree of objects, each with
its numbers, its strings and the objects in it. It can keep the file's
templates too, by which `xfile::layOut` makes an object's numbers and strings
the bytes of a program's structure.

## What Reluva supports

Text and binary files, with reals of 32 or 64 bits. Compressed files
(`com `) are refused: the documentation gives them no format.

What the objects mean is Direct3D Retained Mode's:
[d3drm.md](x86/d3drm.md).

## The format

- **The header,** 16 bytes: `xof `, a version (`0302`), the kind (`txt `,
  `bin ` or `com `) and the size of its reals (`0032` or `0064`).
- **Templates** (`template Name { <UUID> members [ restrictions ] }`) say
  what an object's members are. The objects a file holds can be read
  without them, so Reluva needs them only to lay an object out in memory
  ([dxfile.md](x86/dxfile.md)).
- **An object** is its template's name, a name of its own if it has one,
  and, in braces, its members, objects in it, and references
  (`{ name }`) to objects before it in the file.
- **As text,** array members end with commas and everything else with
  semicolons, so two or three can come together. `//` and `#` start
  comments. Reluva takes any run of commas and semicolons as one, since a
  number's place among the others is enough to say what it is.
- **As binary,** the same is written in tokens: 1 a name and 2 a string
  (a 32-bit length and the bytes), 3 one 32-bit integer, 5 a UUID, 6 and 7
  lists of integers and reals (a 32-bit count and the values), 10 and 11
  the braces, 12 to 20 other punctuation, 31 `template`, and 40 to 52 its
  members' types.
- **A token's size** is 32 bits in DirectX 5's documentation and 16 in
  Direct3D 9's. Reluva judges it from the first, whose upper half is 0
  only if it's 32 *(inferred)*. A string ends with a comma or semicolon
  that is 32 bits even in the later description.
- **A Header object's** flags can say that what follows is in the other
  form. No such file is known, and Reluva doesn't change over.

## Sources and checks

- **Where the facts come from:** "DirectX File Format" in the DirectX 5
  SDK's Direct3D documentation, and Microsoft's Direct3D 9 pages on
  [tokens](https://learn.microsoft.com/en-us/windows/win32/direct3d9/tokens)
  and [their records](https://learn.microsoft.com/en-us/windows/win32/direct3d9/token-records).
- **How it was checked:** `common.unit.x_file` reads text and binary files
  made for it, with each size of token and real, and files cut short at
  every byte, and lays objects out. Galaxy Angel's 2,074 models read whole
  (`reluva-tool ikusa archives`).
- **Confidence:** published unless marked.

## Used by

- The emulator's [Direct3D Retained Mode](x86/d3drm.md), and its
  [`d3dxof.dll`](x86/dxfile.md).
