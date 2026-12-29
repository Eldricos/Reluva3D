# Classic cube representation and lighting normals

The normal Classic setup attaches a complete cube mesh. The executable also
contains helpers for a single upward letter group, but their existence is not
evidence that Classic should switch to that representation during normal play,
review or lid composition. The native renderer retains its complete meshes.
Low Cube Quality selects the angular template, not a face-only representation.

## Original representation evidence

The supplied `Boggle.exe` identity is recorded in
[graphics options](graphics-options.md#original-settings-and-evidence).
Read-only inspection and isolated calls establish:

| Entry | Observed contract |
| --- | --- |
| `0x440080` | Constructor clears the single-face state and full-mesh pointer; initializes seven vertex-cache pointers. |
| `0x440f60` | Normal initialization clones the complete template and attaches it to the cube's frame. It does not create or enable a single-face visual. |
| `0x441a90` | Separate preparation creates a mesh and copies the upward direction's group into it. |
| `0x441b10` / `0x441bb0` | Separate switch helpers remove the old visual and attach the other representation; the state changes only after both operations succeed. Repeated requests for the current representation do nothing. |

An external probe supplies invented objects, group maps and capture-only
frame/mesh services. All **128 cases** pass: 12 constructor cases with different
initial memory/input values, 48 full-initialization cases covering style and
vertex-cache variations, 32 switch guard/failure cases, and 36 upward-group
creation cases. Every full-initialization case attaches the complete template.
This verifies setup and API/state contracts, not rendered driver pixels.

A static survey finds the three separate preparation/switch wrappers at
`0x4433d0`, `0x443440` and `0x4434b0` in seven method tables. It finds no direct
calls to those wrappers or explicit indirect calls through the `0xb8` creation
or `0xbc` enable-single-face slots in this executable. The restore-full slot is
`0xc0`; calls at that offset also belong to unrelated interfaces, so slot
numbers alone do not identify a mesh operation. The constructor and normal
setup support the native full-mesh policy. This survey is not a proof about
every possible dynamically dispatched call, other game modes or external driver
behavior; no speculative switch or new user setting is introduced.

Original instructions, disassembly, reference probes and captured payloads stay
outside Git and never execute in the native engine runtime.

## Normal-length correction

The supplied rounded template has 470 normals, with lengths approximately
**0.986031 to 1**. The angular template's 24 normals have unit length. The
previous native Lambert calculation used the exported lengths directly, so
shorter normals reduced directional lighting despite describing the same
direction. The geometry reader accepts small normal-length deviations; they
are not malformed resources.

`CubeRenderer::prepare` now normalizes its private corner and flat-face lighting
normals once. It preserves the original parsed mesh, positions, topology, UVs,
materials and geometry digest. Rigid cube rotations preserve those lengths.
Both High's vertex colours and Low's source-face colour use the unit directions;
Lighting Off bypasses them as before. No normal repair is applied to invalid
zero/nonfinite input: the existing geometry validation rejects it first.

The supplied CD's `DIRECTX/D3DRM.DLL`, SHA-256
`87683194d12694183bb38f15d21425297dc92854a2e5313f019e99e9e34529dd`,
provides an independent vector-math reference. Its `D3DRMVectorNormalize` export
at RVA `0xdfb0` was checked against unit-vector mathematics for 49 invented
nonzero vectors/scales and all 494 supplied template normals. Across **543
comparisons**, the maximum component error is below **4.51e-8**. This is an
isolated vector-export comparison, not an original lighting/rasterizer oracle.
The native change uses independently authored unit-vector Lambert shading;
specular response, exact light conventions, interpolation and driver pixels
retain their separate comparison limits.

## Verification

Invented-mesh tests vary accepted normal lengths independently while retaining
their directions. Both styles, board sizes, quality/lighting choices and three
lid/playing camera poses retain identical expected shading, selection, geometry
and picking. Parsed resource normals remain untouched.

An external comparison with the preceding authored renderer checks **96
supplied-data frames**. Only the 24 lit rounded frames change: 187,349 pixel
samples differ, with maximum channel delta **1**. All angular/unlit frames and
all alpha/coverage values are identical. All **1,968** sampled centre/picking
comparisons are unchanged. These are native regression comparisons, not
original-game screenshots. No retail image or mesh is a committed fixture.

The supplied-data artwork checker still covers 58 states. Its updated digest is
`5d9be6be548c11b0d9d92a6b7d10fece`; the High-only subset is
`fe5a7ab80c9b1cf9b615bfdebb637161`, and the default-lit subset is
`0644ebbff85b7c39fc82dd4515b79100`. These intentionally supersede the preceding
normal-length-dependent artwork baselines. Only artwork metadata and its
fresh-import counterpart change. No new import or game files are needed.


The completed pass builds without compiler warnings. All 71 applicable CTest
checks pass, including all 48 Boggle checks against the complete installation;
ten unrelated id Tech 3 checks skip. The twelve cube-renderer cases pass focused
ASan/UBSan with leak detection disabled for the execution tracer. All 737
installed files retain their manifest SHA-256 values, and the restored CD DLL
matches its recorded SHA-256. The owner subsequently confirmed this lighting
correction works. The later [material-highlight pass](specular-lighting.md)
retains these unit normals while adding a separate native specular contribution.
