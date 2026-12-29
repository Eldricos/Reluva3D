# Classic triangle-edge coverage

The complete cube renderer now gives a shared edge to one of two adjacent,
non-overlapping triangles using the standard top-left fill convention. Drawing
and picking use the same coverage predicate. Integer pixel centres, projected
vertices, geometry, UVs, depth interpolation and lighting calculations are
unchanged. No new option, resource, import or dependency is needed.

## Native discrepancy and correction

The preceding edge test accepted every zero barycentric edge value. Both
triangles could therefore claim a pixel exactly on their shared edge. With
equal depth and different face shading, the first submitted triangle supplied
the colour. Reordering an otherwise identical adjacent pair could change its
seam pixels.

The revised predicate retains the existing inside/outside tests, then applies
top-left ownership only to exact zero-edge samples. With positive winding,
upward edges and horizontal rightward edges are inclusive. With negative
winding, the predicate reverses each edge direction first. The interpolation
weights themselves are unchanged. This preserves the existing two-sided mesh
path and does not add backface culling. Equal-depth overlapping/coincident
surfaces still have the preceding depth-tie policy; this change concerns shared
edges between adjacent triangles.

The convention is described in Microsoft's published
[rasterization rules](https://learn.microsoft.com/en-us/windows/win32/direct3d9/rasterization-rules).
The predicate is independently authored. It is a native consistency correction,
not a claim that a modern API description or synthetic fixture establishes the
1997 driver's exact pixels. Original rasterization, tessellation and device
appearance remain comparison work.

## Authored regression

An invented cube splits its two caps into triangle pairs with different lighting
normals. Reordering only each adjacent pair changes no geometry or attributes.
The preceding authored renderer produces different frames in all **16 cases**
covering two board sizes, two styles, two qualities and both winding directions.
The corrected renderer produces identical frames in all 16 cases.

A deliberately inverted cap placement exposes the existing reverse-wound,
two-sided path. The test also checks opaque interior coverage across the shared
diagonal and picking at every cube centre and integer samples along the internal shared
diagonal. Other faces retain their relative
order so the test isolates adjacent-pair ownership from overlapping surfaces.
All fixture vertices, normals, materials and textures are invented; no original
mesh or screenshot is a fixture.

## Supplied-data comparison

An external comparison with the preceding authored renderer checks **96 cube-only
RGBA overlays**
across both boards, styles, qualities, lighting/selection states and three
lid/playing camera poses. All 96 frames change, in **181,060 pixel samples**.
Every changed sample lies on a projected triangle edge; all non-edge RGBA bytes
are identical. There are 56,528 opaque-to-uncovered boundary samples and no
newly covered samples outside the preceding coverage. Maximum RGBA delta is
255, including alpha transitions. These counts include repeated views/states. Coverage is measured before
composition with the existing game/video background, not as final framebuffer
transparency.
All **1,968** sampled cube-centre/picking results remain unchanged.

The edge mask enumerates exact integer lattice points on cached projected
triangle segments. A diagnostic copy of the authored renderer exposes that
cache outside Git and matches the production draw byte-for-byte in every
sampled state. This is a native before/after comparison, not an original-driver
image oracle. Research code, cached vertices, raw frames and retail resources
stay outside every Git worktree.

The 58-state installed artwork digest becomes
`511e19caf7f1aec99c985f01e520798f`; its High-only subset is
`ca7a43ca1f2fd5599d82ef863faae363`, and its default-lit subset is
`56bfe190e5588645967fe6f491a74d08`. These intentionally supersede the preceding
inclusive-edge baselines. Geometry retains digest
`e985c393b66b88890345759e0ab219fc`. Only artwork metadata and its matching
fresh-import row change; gameplay, AI, dictionaries, fonts and media records
remain unchanged.


The completed pass builds without compiler warnings and passes all 71 applicable
CTest checks, including all 48 Boggle checks against the complete installation;
ten unrelated id Tech 3 data checks skip. All fourteen cube-renderer cases pass
focused ASan/UBSan with leak detection disabled for the execution tracer. All
737 supplied install files retain their manifest SHA-256 values. The owner
confirmed this stage works on Windows. No re-import is needed.
The later [fractional-UV correction](fractional-uv-precision.md) supersedes
these historical artwork digests while retaining this coverage predicate.
