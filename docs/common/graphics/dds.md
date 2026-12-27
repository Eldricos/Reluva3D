# DDS textures (`.dds`)

## What it is

DirectDraw Surface files, the textures Direct3D 7 to 9 games ship:
a header much like DirectDraw's `DDSURFACEDESC2`, then the pictures, a
texture's mipmaps among them. Read by `src/image/dds.cpp`
(`image::dds::read`, `image::dds::decode`, and `image::dds::toTexture`
for the 3D renderer). DXT1 to DXT5's blocks (BC1 to BC3) are decoded by
`src/graphics/bc_decode.cpp` (`gfx::decodeBlock`, `gfx::decodeLevel`),
which `image::decodeDxtBlock` calls by FourCC for the
[x86 emulator's DirectX and OpenGL](../x86/directx.md), and the 3D
renderer for a device without the formats
([renderer3d-plan.md](../../renderer3d-plan.md#phases), phase 2).

## What Reluva supports

- **Kinds:** 2D pictures, cube maps (any of their six faces) and volume
  textures, each with its mipmaps.
- **Formats:** DXT1 to DXT5; and uncompressed RGB, luminance and alpha of
  8, 16, 24 or 32 bits a pixel, by their channels' masks (A8R8G8B8,
  X8R8G8B8, R8G8B8, R5G6B5, A1R5G5B5, A4R4G4B4, L8, A8L8, A8 and the
  like).
- **Decoded** to RGBA8, rows top first, a volume's slices one after
  another; a format without alpha is opaque. DXT2 and DXT4 are read as
  DXT3 and DXT5, their colours left multiplied by their alpha, as
  they're stored.
- **Not read:** files with Direct3D 10's `DX10` header, other FourCCs
  (ATI's, YUV, floating point), and pitches other than the width's
  bytes. Each is refused with the reason, as is a file cut short of its
  pictures or holding more mipmaps than its size has.
- **As the renderer's textures** (`image::dds::toTexture`): a
  `gfx::TextureDesc` of the file's type, size and levels, and each face's
  levels. DXT1, DXT3 and DXT5 stay as they're stored, as BC1, BC2 and BC3
  (DXT2 and DXT4 as BC2 and BC3, their colours left multiplied); every
  other format is decoded to RGBA8 as above. A cube always has six faces:
  those the file hasn't are given as zero bytes *(Reluva's choice, as
  the renderer's cubes have six; every cube of Star Trek: Legacy has
  all six)*. Sampled
  linearly between its levels, wrapping, until the caller says otherwise.
- `reluva-tool dds <file.dds> [out.png] [-face n] [-level n]` prints a
  file's header and levels, and writes one face's level as a PNG.

## The format

All little-endian. `DDS ` (0x20534444), then the 124-byte `DDS_HEADER`:

| Offset in the header | Field | Read as |
|---|---|---|
| 0 | `dwSize` | 124 |
| 4 | `dwFlags` | kept; not trusted (below) |
| 8, 12 | `dwHeight`, `dwWidth` | the top level's size; 1 to 16,384 |
| 16 | `dwPitchOrLinearSize` | not used: the pitch is worked out |
| 20 | `dwDepth` | a volume's slices |
| 24 | `dwMipMapCount` | the levels; 0 is one |
| 72 | `DDS_PIXELFORMAT` (32 bytes) | size, flags, FourCC, bits a pixel, and the red, green, blue and alpha masks |
| 104, 108 | `dwCaps`, `dwCaps2` | `DDSCAPS2_CUBEMAP` (0x200) and its faces (0x400 to 0x8000), `DDSCAPS2_VOLUME` (0x200000) |

- **Which fields hold:** Microsoft's guide says not to rely on
  `DDSD_CAPS`, `DDSD_PIXELFORMAT` and `DDSD_MIPMAPCOUNT` being set, as
  some writers leave them out, so the caps decide the kind and the count
  of mipmaps is taken as it is.
- **The pixel format's flags:** `DDPF_ALPHAPIXELS` 0x1, `DDPF_ALPHA` 0x2,
  `DDPF_FOURCC` 0x4, `DDPF_RGB` 0x40, `DDPF_YUV` 0x200,
  `DDPF_LUMINANCE` 0x20000. A channel is read by its mask and scaled to
  0 to 255, rounded.
- **The pictures** follow the header. A cube's faces come in the order
  +X, -X, +Y, -Y, +Z, -Z, those it has, each with all its levels; each
  level of a volume holds its slices, the depth halving with the sides.
  A level is (width × bits + 7) / 8 bytes a row, or for DXT, a block of
  4 × 4 pixels for each started 4 × 4 (8 bytes for DXT1, 16 for the
  others). A cube naming none of its faces is read as having all six
  *(inferred)*; every cube of Star Trek: Legacy's
  names all six.

### DXT blocks

- **Colours** (DXT1's 8 bytes; the last 8 of the others'): two 5:6:5
  colours, then a 2-bit code a pixel, by rows. Each channel is widened by
  its top bits repeated below. Codes 2 and 3 are the mixes ⅔ and ⅓ of
  the way, rounded; in DXT1 with the first colour no greater than the
  second, code 2 is halfway and code 3 transparent black.
- **DXT2 and DXT3's alpha:** 4 bits a pixel, times 17.
- **DXT4 and DXT5's alpha:** two alphas, then a 3-bit code a pixel: the
  first greater, six mixes between them; otherwise four, then 0 and 255.

## Sources and checks

- **Where the facts come from:** Microsoft's documentation of
  [`DDS_HEADER`](https://learn.microsoft.com/en-us/windows/win32/direct3ddds/dds-header),
  `DDS_PIXELFORMAT` and the
  [programming guide for DDS](https://learn.microsoft.com/en-us/windows/win32/direct3ddds/dx-graphics-dds-pguide),
  and of the block-compressed formats.
- **How it was checked:** `tests/common/dds.cpp` (`common.unit.dds`)
  writes and reads 2D pictures with mipmaps in several uncompressed
  formats, DXT1 of a size not a multiple of 4, DXT3, cubes of DXT5 with
  all faces and with two, a volume with mipmaps, files refused, and
  damaged files; and files as textures (each FourCC's format, X8R8G8B8
  made opaque, a cube of two faces given six, a volume's levels, a file
  cut short). `tests/common/bc_decode.cpp` (`common.unit.bc_decode`)
  checks blocks made up there against the rules above: both kinds of
  DXT1 block (with equal colours the three-colour kind), DXT3's nibbles,
  both kinds of DXT5's alpha, a channel's widening, a level not of whole
  blocks and a volume's slices. The blocks are also checked by
  `common.unit.directx6`, and on a GPU against the GPU's own decoding by
  `common.unit.renderer3d` (Mesa's software Vulkan within 1 of these
  rules).
- **Star Trek: Legacy's files** (1.0, 1.1 and 1.2 the same): 3,307,
  every one read as a texture (`reluva-tool stlegacy textures`, the
  game-files test's assets step): 2D 3,274, cube 4, volume 29; DXT5
  1,737, DXT1 1,311, DXT3 35, A8R8G8B8 115, X8R8G8B8 109; every DXT
  file's size a multiple of 4; 280 of one level, the other 3,027 with
  their levels down to 1 × 1 (3 to 12 of them). 594 of the DXT1 files
  have texels of its one-bit alpha.
- **Confidence:** published unless marked. That it reads every one of
  Star Trek: Legacy's files is confirmed; that it decodes them as
  Direct3D does isn't checked, and GPUs decode the colours' mixes within
  a little of each other, not to the bit.

## Used by

- **`stlegacy`**: Star Trek: Legacy's textures
  ([graphics.md](../../engines/stlegacy/research/graphics.md#textures)),
  and D3DX9's stand-in reading their sizes
  ([d3dx9.md](../x86/d3dx9.md)).
- The x86 emulator's [Direct3D and OpenGL](../x86/directx.md), for DXT
  blocks.
