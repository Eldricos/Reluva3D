# Comparing differently sized Classic captures

`frame-compare` now has an explicit scaled mode for the original VM's 640x480
view and the native 800x600 view. It also accepts independent crop rectangles,
so window borders or different screenshot origins can be excluded without
writing a resized/cropped derivative image. This is an offline measurement tool;
it changes no gameplay, cursor handling, renderer pixels, audio or imports.

## Commands

Existing strict comparisons retain their syntax and equal-canvas requirement:

```text
reluva-tool boggle frame-compare reference.png native.png
reluva-tool boggle frame-compare reference.png native.png x y width height
```

Scaled mode maps the full reference image onto the full native image unless
both rectangles are supplied:

```text
reluva-tool boggle frame-compare reference.png native.png --scaled
reluva-tool boggle frame-compare reference.png native.png --scaled rx ry rw rh nx ny nw nh
```

The first rectangle is in reference-image pixels; the second is in native-image
pixels. Coordinates start at the decoded image's top-left corner. Width/height
are positive pixel counts and regions are half-open: x through x + width - 1,
y through y + height - 1. Rectangles may differ in size, origin and aspect ratio;
there is no automatic border detection, letterbox removal or alignment search.
Use the actual measured content rectangles. With client-only 640x480/800x600
captures, the full-image `--scaled` form records those dimensions directly.

For example, on Windows, substitute the actual tool and research locations:

```powershell
& 'C:\ReluvaBuild\Release\reluva-tool.exe' boggle frame-compare 'C:\BoggleResearch\vm.png' 'C:\BoggleResearch\native.png' --scaled
```

Keep captures, reports and any original-game bytes outside every Git worktree.
Both images are read-only; the tool writes no images or game data. Supported
encoded image formats are those of the existing common decoder, including PNG,
BMP and TGA. Encoded inputs remain capped at 32 MiB each and decoded canvases
at 4096x4096. Malformed images, invalid/overflowing rectangles and missing files
fail explicitly. Exit 2 means command syntax/number parsing failed; exit 1 means
an image/comparison failed; exit 0 means measurement completed, even when pixels
differ. The tool supplies no automatic pass/fail tolerance.

## Sampling and reports

Scaled mode reports both rectangles before the existing RGB metrics. Counts
refer to pixels in the native region. Alpha remains ignored. Maximum delta,
mean absolute channel error and RMS channel error retain their 0-255 units.

For native-region column i, the reference column is:

```text
rx + floor((2*i + 1) * rw / (2*nw))
```

Rows use the corresponding vertical expression. This samples at pixel centres
with nearest neighbours, including downscaling and one-pixel regions. Halfway
ties select the greater source index. No interpolation, blur or colour-space
conversion is introduced, and no temporary resampled image is allocated.
At equal region dimensions this reduces exactly to the preceding strict pixel
comparison. Integer mapping and metric accumulation use bounded 64-bit arithmetic.

Nearest-neighbour scaling is a reproducible comparison convention, not evidence
of the original renderer's filtering or Windows display/DPI behavior. Downsampling
can omit source details. Reports must retain the transform, capture dimensions,
build, mode, graphics options, region and observation uncertainty. Match game
phase and board/orientation for gameplay regions. A transformed match does not
establish original driver pixel identity, font hinting, OS cursor ownership,
input latency or audio timing.

## Authored validation

Four new cases check independent 2-to-3 and 3-to-2 mappings, one-pixel expansion
and reduction, separate crop origins/padding, alpha exclusion, analytical RGB
metrics, strict-result equivalence, malformed buffers, dimension/region limits
and reset of stale results after failure. A separately constructed four-source
to five-output pattern checks every pixel of a 640x480 to 800x600 comparison;
changing its final pixel produces exactly one changed native pixel.

All fixtures are independently invented. Original captures and derived pixels
are not committed. The owner confirmed the preceding
[normalized atlas-placement stage](atlas-addressing.md) works. Original driver,
font and OS-pointer comparisons remain open; this tool makes their measurement
procedure explicit.

The completed pass builds without compiler warnings and passes all 72 applicable
CTest checks, including all 49 Boggle checks against the complete installation;
ten unrelated optional id Tech 3 data checks skip. The four focused comparison
cases and 31 CLI cases pass ASan/UBSan with leak detection disabled for the
execution tracer. CLI checks cover both modes, crop parsing, dimension errors,
invalid numbers, incomplete arguments, missing/malformed/oversized inputs and
640x480/800x600 comparisons. Research scripts and generated test images stay
outside Git.

All 737 supplied installation files retain their manifest sizes and SHA-256
values. Existing artwork and other game-data records are unchanged. The owner
confirmed the scaled mode works on Windows; no game re-import is needed.

The [observed-board command](observed-board-comparison.md) subsequently renders
a supplied top-face layout in memory before comparing, so a VM shuffle does
not need to match a native seed. Its physical-pose and artwork-layer limits
are recorded separately.
