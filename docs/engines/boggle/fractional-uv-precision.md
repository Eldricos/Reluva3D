# Classic fractional texture-coordinate precision

The complete cube renderer now retains fractional atlas coordinates through
perspective interpolation. Previously, mapping a unit UV to a letter tile
truncated each vertex to a whole texel before interpolation. This shifted
samples even for a symmetric face and made its centre depend on whether the
face had an additional centre vertex.

The independently authored correction keeps texel coordinates in Q16 and divides
by 65536 only at the final texture fetch. Unit UVs were already cached in Q16;
that cache, the letter/Qu rectangles and their existing right/bottom one-texel
insets are unchanged. The sampler still truncates nonnegative coordinates to
the containing texel. This pass adds no filtering or new atlas-addressing rule.
It preserves geometry, projection, perspective weights, depth testing, shared-edge
coverage, lighting, selection and picking. No import or option changes are needed.

## Original API evidence and limits

An external isolated probe executes the supplied CD retained-mode library's
vertex upload/readback and full-mesh clone APIs, then Boggle's group-copy helper.
Eight invented UV pairs, including decimal fractions and adjacent floats near
one half, are exercised with the four observed quality flags: 32 combinations,
96 direct vertex samples, 96 cloned samples and 96 group-copy samples. Both U/V
float bit patterns survive exactly in all 288 vertex samples. The original API
therefore retains fractional coordinates along these paths.

This is evidence about original API data precision, not an original GPU pixel
oracle. The native renderer retains Q16 precision rather than every float32 bit.
Exact original filtering, normalized atlas addressing, camera/subpixel rules,
tessellation and specular response remain separate comparison work. In particular,
this correction does not validate the retained native tile insets against the
original driver.

The probe uses private emulated memory and invented inputs; it does not launch
the original game, touch the host registry or execute original instructions in
the native game runtime. Original files, probe code and raw outputs remain
outside every Git worktree. The supplied Boggle.exe SHA-256 is
`5768d2fbdaf5435deb2cc2e076f1756736f0178532195f73b2e19ee114395639`;
the CD D3DRM.DLL SHA-256 is
`87683194d12694183bb38f15d21425297dc92854a2e5313f019e99e9e34529dd`.

## Authored regression and arithmetic

An invented cube uses symmetric 0.1/0.9 UV endpoints and an atlas encoding texel
coordinates in RGB. A frontal camera gives exact integer cap/centre projection.
Its coarse cap and a copy split around an added centre vertex must both sample
the analytical centre: A = (42, 42, 17), Qu = (128, 213, 19), under the retained
native atlas rectangles. Both board sizes, styles and qualities cover 16
configurations and 328 cube-centre samples, including centre/picking checks.
All 328 samples fail the analytical/subdivision comparison in the preceding
renderer and pass after correction. This calibrated centre-sample property does
not claim arbitrary whole-frame invariance under retessellation.

The 512-pixel atlases bound texel-Q16 coordinates to 511 * 65536. Each existing
interpolation weight is at most 2^30. Even the conservative sum of three maximum
weighted coordinates is below 1.1e17, within portable signed 64-bit arithmetic,
including Visual Studio 2022. No wider integer extension is required.

## Supplied-data comparison

An external before/after audit renders 96 cube-only RGBA overlays across both
boards, styles, qualities, lighting/selection states and three camera poses.
All 96 frames change texture samples: 1,366,134 changed pixel samples, maximum
RGB delta 255. Alpha coverage and all 1,968 sampled cube-centre/picking results
are identical. Replacing both atlases with constant white gives byte-identical
frames in all 96 states, isolating the change to texture sampling rather than
lighting, depth or coverage. These are native before/after comparisons, not
original-driver image matches; counts include repeated states/views.

The 58-state installed-artwork digest is now
`9e973a97b103037bcd16ac181b56a12d`; the High-only subset is
`c05e3a6e332e15762f411c2afdd772ef`, and the default-lit subset is
`ed8c8d691c7cc211e657658fb8efb4e7`. These supersede the artwork baselines from
[shared-edge coverage](raster-edge-coverage.md). Geometry retains
`e985c393b66b88890345759e0ab219fc`. Only artwork metadata and its matching
fresh-import row change; other resource records are unchanged.

The production build is warning-free. All 71 applicable CTest checks pass,
including all 48 Boggle checks against the complete installation; ten unrelated
id Tech 3 data checks skip. All 15 cube-renderer cases pass focused ASan/UBSan
with leak detection disabled for the execution tracer.

All 737 supplied installation files retain their manifest sizes and SHA-256
values, and the CD DLL retains its recorded hash. The owner confirmed this
precision correction works on Windows. No re-import is needed.

The subsequent [normalized atlas placement](atlas-addressing.md) supersedes
the retained native rectangles and artwork baselines above while preserving
fractional interpolation. Exact driver filtering/addressing remains open.
