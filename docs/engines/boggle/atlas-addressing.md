# Classic normalized letter-atlas placement

The cube renderer now places letter tiles at exact normalized sixths of each
512-pixel atlas. The preceding renderer rounded tile origins down and shortened
their right/bottom endpoints by a texel. Retaining fractional UVs inside those
rectangles fixed early vertex rounding, but still stretched the letter texture
to a smaller, uneven rectangle. This pass removes that remaining coordinate
approximation.

## Original coordinate evidence

The loader's measured transform is U = corrected_u / 6 and
V = (5 + source_v) / 6. The four rounded-face mirrors remain as recorded in
[cube template mapping](cube-textures.md). An isolated external probe executes
that original loader segment with five invented UV pairs, including endpoints,
asymmetric fractions and the centre. All 12 style/face states and 60 vertex
samples match the normalized transform exactly as float32 values.

The original letter-update function at VA 0x441c50 uses a five-column letter
index. Moving from old to new adds (new_column - old_column) / 6 to U and
subtracts (new_row - old_row) / 6 from retained-mode V. The original index helper
runs in the probe and maps uppercase English A-Z to 0-25; Qu uses Q's index 16
and its separate atlas. All 27 old/new labels across six faces pass: 4,374
update states and 21,870 vertex samples, comparing the exact expected float
operations. Their maximum deviation from direct rational placement is
0.0000203451 texels, from the original intermediate float rounding. The loader
and update checks capture 4,390 uploads, including four intermediate mirror
uploads.

Only string copy/assignment/destruction and mesh upload services use invented
stand-ins; indexing and coordinate calculations execute the supplied original
instructions in private emulated memory. Original EXE identity is recorded in
[fractional UV precision](fractional-uv-precision.md). No original instructions
execute in the native engine runtime. Probes, disassembly, raw vertices and
retail files remain outside every Git worktree.

These checks establish coordinate data and letter offsets. They do not establish
original texture filtering, addressing at the outer atlas boundary, subpixel
projection or final driver pixels. Direct rational placement also avoids the
original update path's accumulated float rounding; it is not bit-identical to
every original transition.

## Independent native mapping

For the native top-left image origin, U = (column + local_u) / 6 and
V = (row + local_v) / 6, where local_v already incorporates the source/image
vertical flip. Corrected face mirrors, top auto-orientation and Qu texture
selection retain their preceding behavior.

Prepared unit UVs remain Q16. Drawing keeps (column * 65536 + local_u) * 512
and the corresponding row expression as integer numerators through perspective
interpolation. Only the final fetch divides by 6 * 65536 to select the containing
texel. This preserves fractional tile origins and spans without rounding a
sixth to a texel or shrinking individual tiles. The outer atlas endpoint clamps
to pixel 511 for memory safety; this remains an explicit native sampling choice,
not a verified original driver addressing mode. Filtering is unchanged.

The largest numerator is 6 * 65536 * 512 = 201,326,592, within signed 32-bit
storage. With the existing per-weight bound of 2^30, a conservative sum of three
weighted numerators is below 6.49e17, within portable signed 64-bit arithmetic,
including Visual Studio 2022. Geometry, integer projection, depth weights,
lighting, selection, shared-edge coverage and picking are unchanged.

## Authored regression

The analytical centre test now covers every English letter and Qu, with both
0/1 and symmetric 0.1/0.9 UV endpoints. Uniform A/Qu boards and two mixed-letter
layouts cover 64 configurations and 1,312 cube-centre samples across both board
sizes, styles and qualities. Coarse caps and copies split around an added
centre vertex must agree with the analytical floor((column + 0.5) * 512 / 6)
and corresponding row sample. The preceding renderer fails 880 of these
analytical samples; the correction passes all 1,312. This calibrated centre
property does not claim arbitrary whole-frame retessellation invariance.

For example, Qu's centre is now atlas texel (128, 298); the preceding native
rectangle sampled (127, 298). Ordinary A remains (42, 42). The test's coordinate
atlas is independently invented and uses distinct encoding for Qu.

A separate constant-UV fixture checks all four endpoint combinations for A, E,
Z and Qu, including a coordinate of exactly one at the bottom of the atlas.
Both board sizes, styles and qualities cover 32 configurations and 656 centre
samples. Expected containing texels, outer clamping and picking all pass.
No original image or vertex array is a test fixture.

## Supplied-data comparison

An external before/after audit renders 96 cube-only overlays across both board
sizes, styles, qualities, lighting/selection states and three camera poses.
All 96 frames change texture samples: 1,768,560 changed pixel samples, maximum
RGB delta 255. Alpha coverage and all 1,968 sampled cube-centre/picking results
are identical. Constant-white atlases give byte-identical frames in all 96
states, checking unchanged lighting, depth and coverage. Counts include repeated
views/states. This is a native before/after audit, not an original-driver pixel
comparison.

The 58-state installed-artwork digest is now
`65bd6d54e16b9ad16d21687d0eae6332`; its High-only subset is
`1b2ffc65e9a8125bae3ff35f914c548a`, and the default-lit subset is
`05299d713c7808684de0b74ba2f9f962`. These supersede the fractional-UV artwork
baselines. Geometry retains `e985c393b66b88890345759e0ab219fc`.
Only artwork metadata and its matching fresh-import row change; gameplay,
AI, dictionaries, fonts and media records are unchanged.

The production rebuild emits no compiler warnings. All 71 applicable CTest
checks pass, including all 48 Boggle checks against the complete installation;
ten unrelated optional id Tech 3 data checks skip. All 16 cube-renderer cases
pass focused ASan/UBSan, with leak detection disabled for the execution tracer.

All 737 original installation files retain their manifest sizes and SHA-256
values; the CD retained-mode DLL retains its recorded hash. Windows appearance
regression of this atlas-placement correction remains pending. No re-import
is needed.
