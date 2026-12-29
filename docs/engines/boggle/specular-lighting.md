# Native cube material highlights

The complete Classic cube renderer now uses each mesh material's specular RGB
and shininess, in addition to its existing diffuse/emissive shading. Lighting
On enables the native highlights; Lighting Off retains unlit material colours.
Both variants, mesh styles and rendering qualities share this path. No new
setting, resource, import or dependency is required.

This is independently authored **Blinn–Phong** shading from verified material
inputs. The original driver's precise specular model, viewer convention and
rasterization are still comparison work; the API checks below establish
material state, not original highlight pixels.

## Supplied data and original API checks

Both supplied cube templates have seven materials. Every material specifies
specular RGB **(1,1,1)** and shininess **50**. Their diffuse/body colours differ
as already recorded by the geometry reader. The native parser retained these
properties previously, but the renderer discarded them when preparing triangles.

An isolated probe loads the supplied CD's `DIRECTX/D3DRM.DLL`, SHA-256
`87683194d12694183bb38f15d21425297dc92854a2e5313f019e99e9e34529dd`,
in the external analysis workspace. Original `Direct3DRMCreate`, material and
mesh methods execute there. Single-threaded synchronization/TLS/event stand-ins,
private memory and absent registry defaults replace host services; the probe
creates no real window/device and reads or changes no host registry.

All **144 material/group checks** pass across six powers (0, 1, 2, 8, 50, 100),
three specular colours, four observed quality flags and normal/red group colours.
`CreateMaterial` defaults to white specular RGB. `SetGroupMaterial` and
`GetGroupMaterial` preserve material identity; `SetGroupColorRGB` and
`SetGroupQuality` preserve that material's power and specular RGB. Thus selecting
red letter groups does not itself recolour the attached specular material.
The same 144 state combinations also pass through original full-mesh `Clone`
and Boggle's group-copy helper at VA `0x440250`: another **144 clone** and
**144 group-copy** checks preserve power and specular RGB. The supplied EXE is
loaded only in the external process; private allocation/free stand-ins support
that helper, while its mesh/material methods use the original CD DLL.
Original binaries, probes, disassembly and captured payloads remain outside Git
and never run in the native engine runtime.

## Native response

Prepared triangles retain specular colour/power and their source face's first
position alongside the already normalized lighting normals. The camera retains
its world-space eye position for lighting only, using the transpose of its
measured orthonormal view basis to convert local translation. The existing
quantized projection, UVs, clipping, depth buffer and picking are unchanged.

The native model uses the existing white directional light and a unit vector
from each vertex toward the camera. It normalizes their sum into a half vector,
raises the clamped normal/half-vector dot product to the material's power, and
scales the material's specular RGB. A light-facing guard prevents highlights on
normals facing away from the directional light. Zero power, black specular,
Lighting Off and degenerate viewer/half vectors produce no highlight.

High interpolates the independently computed vertex highlight colours. Low
uses a constant highlight from the source face's first vertex, preserving that
position across ear triangulation just as it preserves its first normal.
Diffuse/emissive colour still modulates the texture; the reflected highlight is
added afterward with per-channel saturation. Texture ink therefore does not
tint or erase the reflected light. Selection changes only the established
upward diffuse colour, retaining the supplied specular material.

The diffuse light inputs and formula are unchanged. The finite viewer,
half-vector response, vertex rounding and interpolation are native choices,
not a measured original renderer replacement. Exact original lighting,
specular response, filtering and Windows/device appearance remain open.

## Authored tests

Invented dark meshes and black atlases isolate additive highlights from diffuse
colour. Both board sizes, mesh styles and quality paths cover coloured reflection,
shininess falloff, zero-power/black-material guards, Lighting Off, reversed
normals, unchanged selection material, coverage and picking. The existing
Lambert-only test helper now explicitly supplies black specular so its numeric
expectations continue to isolate diffuse shading. Normal-length invariance,
quality/UV/depth, gameplay, lid and pause checks remain active.

Camera tests check known world eye positions for unrotated, quarter-yaw and
quarter-pitch views while retaining all previous integer projection assertions.
These tests establish the authored renderer's contract and do not claim original
VM image equality.


## Supplied-data comparison

An external comparison with the preceding authored renderer checks **96
frames** across both boards, styles, qualities, selection states and three
lid/playing camera poses. All **48 unlit frames** remain byte-identical. The
48 lit frames change in 645,115 pixel samples, with maximum channel delta 247;
bright material highlights can affect dark letter pixels. Alpha/coverage and
all **1,968** sampled centre/picking results remain identical. Before/after
captures were inspected outside Git. This is a native regression comparison,
not original VM pixel validation.

The installed artwork checker still covers 58 states. Its updated digest is
`86dc2b72b63b347881992475ea67bcbc`; the High-only subset is
`5169340b2e9830d9498183d156019837`, and the default-lit subset is
`7a7b973b33e096bf052e7aa1a54bc276`. These intentionally supersede the
pre-highlight artwork baselines. Geometry retains digest
`e985c393b66b88890345759e0ab219fc`. Only the artwork record and corresponding
fresh-import row change; gameplay, AI, dictionaries, fonts and media records
are unchanged. No game file is committed or modified.


The completed pass builds without compiler warnings and passes all 71 applicable
CTest checks, including all 48 Boggle checks against the complete installation;
ten unrelated id Tech 3 data checks skip. All 22 focused renderer/camera cases
(13 cube-renderer and 9 layout cases) pass ASan/UBSan with leak detection disabled
for the execution tracer. All 737 original install files retain their manifest
SHA-256 values, and the CD DLL retains its recorded hash. The owner subsequently confirmed that the native highlights work; exact original
VM/driver appearance comparison remains open. No re-import is needed.
