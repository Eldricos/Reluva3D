# Classic presentation comparisons

`reluva-tool boggle frame-compare <reference> <native> [x y width height]`
compares two decoded images with matching dimensions. An optional rectangle
limits comparison to a board, dialog or word panel. It reports RGB pixels,
changed pixels, maximum channel delta, mean absolute channel error and RMS
channel error. Alpha is ignored. It exports no pixels and makes no automatic
rescaling/alignment assumptions. Encoded inputs are capped at 32 MiB, decoded
canvases at 4096x4096, and invalid regions/dimensions fail explicitly.

The optional `--scaled` mode compares independent reference/native regions and
can compare the original 640x480 client view with the native 800x600 canvas.
It prints the selected rectangles and uses pixel-centre nearest-neighbour
sampling. See [scaled capture comparisons](scaled-frame-comparison.md) for
commands, coordinate conventions and interpretation.

Keep original/native screenshots and all derived output outside Git. Match the
board, orientation, game phase, viewport and settings before comparing. Any
crop/rescale must be recorded rather than interpreted as direct original pixel
parity. Low error in a menu region does not establish gameplay, clocks or AI
parity. Synthetic tests check independent known deltas, region isolation, alpha
handling, scaling and invalid data.

## Decoder and nominal media timing comparison

An external harness decodes the owner's installed files with the native readers
and separately with FFmpeg/ffprobe. Every RGB pixel in all 814 frames matched:

| Clip | Frames |
| --- | ---: |
| Hasbro | 156 |
| INTRO | 377 |
| ClsBut8 / BrkBut8 / BatBut8 / TetBut8 | 30 each |
| SpcBut8 | 51 |
| ClsO1All / ClsM1All | 55 each |

This covers 67,840,800 RGB pixels, with maximum delta, mean error and RMS error
all zero. Both intro PCM streams also match byte-for-byte: 229,320 and 554,190
signed 16-bit samples. Dimensions, frame counts and rational frame rates agree
with ffprobe. Each Cinepak frame's earliest millisecond boundary was checked
against `frameAt`; no fixed-15-fps rounding was substituted for INTRO's
1000000/66667 rational rate. Raw frames, PCM, scripts and full logs remain in
the external analysis directory; only numerical findings are committed.

This establishes decoding and nominal timing, not original application startup
latency, sound-device delay, dropped frames or full-screen pixel matching.
Original mode-button hover/sound triggers are now implemented from the recorded
control-flow evidence in [frontend appearance](frontend.md#selection-clips-and-sound).
Exact lighting/rasterization still requires further original-program comparisons.
The completed AI selection/cadence milestone remains valid independently of these
presentation details; no timing or idle motion is invented to fill the gaps.

## Earlier validation

The normal suite passes 49 checks and skips 28 optional data checks. All 42
Boggle checks applicable to the restored English Classic set pass; full
multilingual resource/dictionary surveys are not run against this partial
restoration. Frontend, round, user-dictionary and options suites pass ASan/UBSan
with LeakSanitizer disabled for the execution tracer. External SDL runs inspect
both variants' roster backgrounds/titles, editor and high-score background,
enter rounds and restore text input. Existing gameplay snapshots and fresh-copy
Classic/AI/audio metadata remain unchanged. Windows validation remains pending.


## Computer movement service steps

The [cursor service-step pass](cursor.md#service-step-presentation-comparison)
closes the gap between measured 50 ms plan movement and the previously smooth
cursor preview. The display now uses per-step integer rounding, level-specific
cube and submit speeds, and the same active-time boundaries as the planner.
This changes intermediate cursor pixels while preserving word choices,
press/release times, final scores and submission deadlines.

A sanitizer-backed comparison against the preceding authored timing code found
identical press/release/deadline values for 5,000 invented plans, with 271,752
sampled cursor boundary states. This regression result does not establish
frame-for-frame original VM parity. Original lighting/palette
rasterization and real OS/audio/display latency remain open. Exact Windows font
hinting/pixel matching also remains a comparison limit of the completed
appearance implementation.

The owner confirmed that the completed appearance pass works. The later
[verified source refresh](../../plans/boggle-1997/inspection.md#verified-source-refresh)
restores the complete installation outside Git and re-establishes all original
resource comparisons. The [idle-cursor probes](idle-cursor.md) now establish its
thinking-phase targets and acceleration. The subsequent native integration is
described below.


The service-step pass builds without new compiler warnings and passes all 51
ordinary tests; 29 optional game-data checks are skipped in this refreshed
workspace. No existing records changed. The cursor suite includes exact sampled
positions plus all four computer levels, both boards/renderers and both turn
modes. The focused 5,000-plan/271,752-sample comparison passes ASan/UBSan with
leak detection disabled for the execution tracer. Original-game and Windows
validation of this pass remain pending; no new game files or re-import are
required.


## Restored full-data validation

The restored 737-file install matches all existing payload SHA-256 values.
All 70 applicable checks pass, including multilingual resource/dictionary
surveys and fresh-copy import comparisons; ten optional id Tech 3 data checks
skip. The import plan grows to 69 files because all rollover WAVs are now
available. Existing decoded gameplay/AI/artwork/media records are unchanged.
[Complete menu PCM comparison and a rollover continuity correction](frontend.md#restored-menu-audio-verification)
close the missing-original-WAV validation gap. Original lighting, exact Windows
font pixels, OS cursor ownership and real application/device latency remain open.

## Pending-word thinking comparison

The [native thinking cursor](idle-cursor.md) now follows verified target selection,
acceleration, integer steps and arrival-without-snapping rules. Word travel starts
at the actual thinking endpoint. The external original-function comparison matches
672 trajectories / 30,720 positions and random-call counts under controlled
projection/OS services. The supplied-data comparison against the preceding authored
planner preserves word choices, paths, holds and pre-word budgets for 64 plans /
3,817 words; cumulative deadlines change where the movement origin changes.
Focused sanitizer checks pass. These are functional and isolated movement checks;
they do not establish full original Windows application/device parity.

The completed pass builds without compiler warnings and passes all 71 applicable
CTest checks, including all 48 Boggle checks against the complete restored install;
ten unrelated id Tech 3 data checks skip. The five thinking cases pass targeted
ASan/UBSan with leak detection disabled for the execution tracer. All 737 original
install files retain their manifest SHA-256 values. Only AI timing/trajectory
metadata and the corresponding imported-copy rows change. The owner should check
visible common-level thinking and pause/resume on Windows; no re-import is needed.

## Final-search cursor comparison

The owner confirmed the pending-word thinking pass works on Windows. The
[final empty-search cursor](idle-cursor.md#final-empty-search-motion) now closes
the remaining automatic search-animation gap for common opponents. It matches
1,344 isolated original-function trajectories / 108,912 sampled positions and
random-call counts under controlled services. Compared with the preceding authored
planner, all word schedules, cube holds and exact retirement boundaries remain
unchanged across 64 supplied-data plans / 3,817 words. Synthetic native game-loop
comparisons cover both boards/renderers/turn modes through search and retirement.
Original lighting/rasterization, exact Windows font pixels, OS cursor ownership
and real application/device latency remain open.

The final-search pass builds without compiler warnings. All 71 applicable CTest
checks pass, including all 48 Boggle checks against the restored full install;
ten unrelated id Tech 3 data checks skip. The seven thinking cases pass targeted
ASan/UBSan with leak detection disabled for the execution tracer. All 737 source
files retain their manifest SHA-256 values. The real-data tool additionally
samples 12,651 final-search positions; its metadata digest and the corresponding
fresh-import row change, while background/gameplay/resource records remain
unchanged. Windows regression of this final-search pass remains pending; no
re-import is needed.

## Pointer yielding comparison

The owner confirmed final-search motion works. The subsequent
[pointer-yield pass](idle-cursor.md#player-movement-during-a-visible-computer-turn)
implements displacement checks, repeated yielding, restoration and zero-velocity
recovery. It matches 192 isolated original-program arbitration streams / 297,792
sampled states and 21 restoration boundaries, plus 2,016 reset-thinking trajectories
/ 92,160 sampled positions. These use controlled OS services, coordinates, time
and random samples; full Windows turn/cursor identity is not established.

Synthetic native game-loop checks cover both boards/renderers/turn modes,
rejection of injected words, resumption and timer expiry during a yield. Ordinary
word selection and holds remain unchanged; interfering delays visible submissions
and can reduce timed scores. Background and cursor-disabled play retain their
existing schedules. The host OS pointer is not warped by the software cursor.

The final snapshot handling preserves the last displayed cursor position on late
frames. All 25 focused cursor/thinking cases pass ASan/UBSan with the changed
motion, planner, cursor and game-loop sources instrumented; leak detection is
disabled for the execution tracer. A supplied-data recovery probe validates 64
plans / 3,817 legal word recoveries and 47 final-search recoveries, preserving
word paths and cube holds with explicit delays. All 737 original install files
retain their manifest SHA-256 values. No new resources, imports, settings or
original-file writes are introduced. Windows mouse-interaction regression of
this pass remains pending.

The final normal build is warning-free and all 71 applicable CTest checks pass,
including all 48 Boggle checks against the restored full install; ten unrelated
id Tech 3 data checks skip. Existing game-data metadata records are unchanged.

## Cube selection material

The owner confirmed pointer yielding works. The next rendering comparison found
that the original recolours selected letter groups red, rather than applying a
cyan tint to the complete cube. The [selection material correction](selection-material.md)
implements those measured group inputs before native lighting and texture
modulation. An isolated original-program probe checks 768 state/scope cases and
246 RGB uploads. This closes the known selection-colour discrepancy in the
complete-mesh renderer; original driver lighting, specular response, palette
quantization, filtering and rasterization remain separate comparison work.

The completed pass builds without compiler warnings. All 71 applicable CTest
checks pass, including all 48 Boggle checks against the restored full install;
ten unrelated id Tech 3 data checks skip. The nine focused renderer cases pass
ASan/UBSan with leak detection disabled for the execution tracer. The expanded
34-state artwork digest is `da97d479b1c88d5f77fa19289f8f2ff0`; its artwork record
and matching fresh-import row change. Resource geometry, gameplay, dictionaries,
AI, fonts and media records remain unchanged. All 737 supplied install files
retain their manifest SHA-256 values. No new game files or re-import are needed.
Windows regression of selected-face colouring and clearing remains pending.

## Classic Lighting control

The owner confirmed the selected-material correction works. The next pass
[traces the original graphics settings and implements Lighting On/Off](graphics-options.md).
Original configuration/default probes cover 125 cases, and group-quality delivery
covers 64 cases / 1,372 uploads. Default-lit rendering retains the preceding
34-frame digest exactly. New unlit/selected checks expand the combined real-data
artwork record to 42 states. Exact driver shading and the Low rendering-quality
path remain comparison work; configuration probes do not establish pixel parity.

The completed pass builds without compiler warnings. All 71 applicable CTest
checks pass, including all 48 Boggle checks against the restored full install;
ten unrelated id Tech 3 data checks skip. The ten renderer cases and two
options cases pass focused ASan/UBSan with leak detection disabled for the
execution tracer. All 737 supplied install files retain their manifest SHA-256
values. Windows regression of the new launcher Lighting checkbox remains pending.

## Rendering Quality High / Low

The owner confirmed Lighting On/Off works. The next pass adds the
[Rendering Quality control](graphics-options.md#rendering-quality-high--low),
retaining High by default and introducing flat source-face colour for Low.
The original configuration/group-quality probes establish the mode flags;
the standard fixed-function provoking-colour rule supplies the native flat path.
The VM report corroborates visible low-quality triangles/blocky shading and
smoothing at High. Original driver pixels/tessellation remain unverified.

The new real-data coverage has 58 states. Its High-only digest and default-lit
subset exactly match the preceding 42- and 34-state baselines respectively.
Low shares geometry, texture/depth interpolation, picking and scoring with High.

The completed quality pass builds without compiler warnings and passes all 71
applicable CTest checks, including all 48 Boggle checks against the restored
full install; ten unrelated id Tech 3 data checks skip. The eleven renderer
cases and two options cases pass focused ASan/UBSan with leak detection disabled
for the execution tracer. All 737 supplied files retain their manifest SHA-256
values. No re-import, new assets or dependencies are required. The owner
subsequently confirmed the native Rendering Quality control works.


## Native Graphics page

The owner confirmed Rendering Quality works. The next pass exposes its two
choices, Lighting On/Off and Cube Quality Low/High on the native Players screen's
[Graphics page](graphics-options.md#players-screen-graphics-page). The six radio
controls, group captions and rectangles come from installed dialog 10806;
the navigation shell is authored. This adds session editing and explicit
transfer to the next Classic game without changing rasterization. The launcher
continues to own persistent target defaults.

Synthetic tests cover standard/extended templates, malformed and overlapping
controls, language selection, fallback/paper drawing, unavailable mesh choices,
focus/repeat/batch guards and draft Done/Cancel. Both variants compare each
changed setting's actual launched gameplay with a direct Classic session and
check that it differs from the default view; choices survive returning from a
round. External supplied-install runs also load the original template, enter
both variants and inspect the Graphics/Players/play frames outside Git.
Exact original property-sheet navigation, fonts and driver pixels remain
comparison limits. No original screenshot or asset becomes a fixture.

The completed pass builds without compiler warnings and passes all 71 applicable
CTest checks, including all 48 Boggle checks against the complete installation;
ten unrelated id Tech 3 data checks skip. The frontend's 35 cases pass focused
ASan/UBSan with leak detection disabled for the execution tracer. Existing
metadata/digests and all 737 supplied file SHA-256 values are unchanged. No
new imports are needed. Windows regression of the Graphics page remains pending.


## Cube representation and lighting normals

The owner confirmed the Graphics page works. The subsequent
[representation audit](cube-visual-scope.md) checks 128 isolated original setup,
creation and switch cases. Normal initialization attaches the full template;
no switch caller was found in the reviewed static sites. The native normal path
retains complete cubes rather than introducing an unobserved face-only switch.

The same pass corrects normal-length-dependent native lighting. Cached private
lighting normals now have unit length; parsed geometry is unchanged. An
independent comparison with the supplied Direct3DRM vector export checks 543
nonzero vectors, including every template normal. It corroborates vector math,
not the original renderer's pixels. A 96-frame comparison with the preceding
authored renderer changes only 24 lit rounded frames, with maximum channel delta
one. All angular/unlit pixels, coverage and 1,968 centre/picking comparisons
remain identical. The linked audit records updated artwork digests; original
specular/rasterization and whole-screen appearance remain comparison work.

The completed normal-length pass builds without compiler warnings and passes all
71 applicable CTest checks, including all 48 Boggle checks against the complete
installation; ten unrelated id Tech 3 checks skip. The twelve cube-renderer
cases pass focused ASan/UBSan with leak detection disabled for the execution
tracer. All 737 original install hashes are unchanged. Only artwork metadata and
its fresh-import row change. Windows regression of the lighting correction
remains pending; no re-import is needed.


## Native material highlights

The owner confirmed the normal-length correction works. The subsequent
[material-highlight pass](specular-lighting.md) retains the supplied specular
RGB/shininess and adds independent Blinn–Phong vertex highlights after texture
modulation. An isolated original Direct3DRM API probe checks 144 material/group
states: group colour and quality changes preserve material identity, power and
specular RGB. Another 144 original full-mesh clones and 144 original Boggle
group-copy calls preserve those properties. These establish original inputs; the native finite-viewer,
half-vector shader is an approximation rather than an original rasterizer oracle.

High interpolates the highlight colours; Low preserves the first source-face
vertex highlight across triangulation. Lighting Off bypasses the contribution.
The 96-frame authored before/after comparison changes only lit frames; all
unlit output, coverage and 1,968 sampled centres/picking results are identical.
The linked page records the new 58-state artwork digests and their scope.
Original specular-model, viewer-convention and driver-pixel matching remain open.


The completed pass builds without compiler warnings and passes all 71 applicable
CTest checks, including all 48 Boggle checks against the complete installation;
ten unrelated id Tech 3 data checks skip. All 22 focused renderer/camera cases
(13 cube-renderer and 9 layout cases) pass ASan/UBSan with leak detection disabled
for the execution tracer. All 737 original install files retain their manifest
SHA-256 values, and the CD DLL retains its recorded hash. Windows/VM appearance
comparison of the native highlights remains pending; no re-import is needed.


## Shared triangle-edge coverage

The owner confirmed native material highlights work. The next pass corrects
[shared-edge ownership](raster-edge-coverage.md): adjacent, non-overlapping
triangles use a top-left fill rule rather than both claiming exact edge samples.
Drawing and picking share the predicate. The authored pair-permutation test
fails all 16 cases with the preceding renderer and passes with the correction,
including reverse winding and opaque shared-diagonal coverage.

A 96-overlay supplied-data comparison confines every changed RGBA sample to a
projected triangle edge. All non-edge bytes and 1,968 sampled centre/picking
results remain identical. The linked page records updated 58-state artwork
digests and coverage counts. Integer projection, interpolation and lighting
math are unchanged. This is a native consistency improvement; exact original
1997 tessellation/rasterization and specular-model comparisons remain open.


The completed pass builds without compiler warnings and passes all 71 applicable
CTest checks, including all 48 Boggle checks against the complete installation;
ten unrelated id Tech 3 data checks skip. All fourteen cube-renderer cases pass
focused ASan/UBSan with leak detection disabled for the execution tracer. All
737 supplied install files retain their manifest SHA-256 values. The owner
confirmed the edge-coverage stage works on Windows. No re-import is needed.

## Fractional texture coordinates

The owner confirmed shared-edge coverage works. The next
[fractional-UV precision pass](fractional-uv-precision.md) retains Q16 atlas
coordinates through interpolation rather than rounding each vertex to a whole
texel. All 328 analytical A/Qu centre samples now pass, including a subdivided
cap; the preceding renderer fails all 328. Original vertex/clone/group-copy APIs
also preserve fractional float bits in 288 isolated samples. This establishes
API precision, not original driver pixel identity.

Across 96 supplied-data overlays, only texture sampling changes: coverage and
1,968 centre/picking checks are unchanged; constant-white atlases produce
byte-identical frames. The linked page records updated artwork digests and the
remaining atlas-addressing/filtering limits. No re-import is needed.

## Normalized letter-atlas placement

The owner confirmed the fractional-UV stage works. The next
[atlas-placement pass](atlas-addressing.md) verifies the original normalized
sixths and five-column English letter/Qu transitions. Native rendering now
removes rounded tile origins and per-tile endpoint shrink while preserving
fractional numerators through interpolation. The expanded analytical fixture
passes all 1,312 centre samples and a separate endpoint fixture passes 656
samples. Original coordinate checks establish data transforms; exact driver
filtering and endpoint addressing remain separate comparisons.

## Matching the observed board

The owner confirmed scaled capture comparison works. The next
[observed-board comparison command](observed-board-comparison.md) reads a bounded
external 4x4/5x5 top-face layout, renders the native round-start artwork in memory
and compares a supplied capture with explicit graphics settings and optional
independent crops. It writes no pixels or persistent game state. It retains
manual-board poses without inventing side lettering, so upward-face crops are
the primary comparison scope. Existing artwork/gameplay records remain unchanged.
