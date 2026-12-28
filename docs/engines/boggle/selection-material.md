# Classic cube selection material

Complete-mesh Classic rendering now colours selected upward letter faces red before
lighting and texture modulation. It replaces the earlier native cyan tint over
the entire cube. Unselected resource colours, shoulder/body materials, cube
poses, texture coordinates, picking and round rules are unchanged. The flat
prototype/fallback keeps its existing selection treatment.

## Original-program evidence

The owner's verified `Boggle.exe` has SHA-256
`5768d2fbdaf5435deb2cc2e076f1756736f0178532195f73b2e19ee114395639`.
The selection routine at `0x442600` sets the selected state and calls the mesh's
`SetGroupColorRGB` with float RGB (0.8, 0.2, 0.2). Deselecting at `0x442720`
clears the state and restores (0.9, 0.9, 0.9). Calls are suppressed when the
state is already correct or when the caller disables visual updates.

The six direction-matched letter-group indexes select the affected groups;
negative/missing indexes are skipped. With the full-group flag set, all six
letter groups are recoloured; otherwise only the upward group is affected.
The single-face representation addresses its separate mesh's group zero.
Shoulder/body groups outside that table are not recoloured. Word-path highlight
and clear routines at `0x4590b0` and `0x4590f0` use these same operations.

An external isolated probe executes the original selection/deselection routines
with invented objects and group maps. Capture-only mesh methods and an invented
upward-face service replace COM/projection dependencies. All 768 cases and 246
colour uploads match the state guards, RGB float bits, full/upward/single-face
scopes and missing-group rules. This establishes material inputs, not original
Direct3D rasterization or pixel colours. No original instructions, group payloads
or probe programs enter Git or execute in the native engine.

## Native scope and verification

The native complete-mesh renderer uses the measured upward-group selection
rule. Original scene setup clears the full-group flag at `0x4204bf`; the alternate
setup path at `0x42085a` enables it. The native pass follows the normal cleared
flag rather than inferring this flag from the mere presence of a full cube mesh. It substitutes the selected diffuse RGB at each
vertex before the existing native lighting function, interpolation and texture
modulation. Body/shoulder triangles retain their supplied diffuse/emissive values.
Selection does not mutate parsed resources or cached materials, so clearing a
selection immediately draws the normal resource colours. Both supplied meshes
use the measured normal grey on their letter groups.

This does not implement original full/one-sided switching. The existing Lambert
lighting, specular omission, palette quantization, filtering and rasterization
retain their documented comparison limits. The owner reports a 32-bit-colour original VM and the presence of graphics
options; 16-bit operation is a possibility, not a verified comparison. The
32-bit setup is the reference for subsequent lighting work. Exact graphics
option labels/values and driver-dependent shading still need original-VM
comparison; no shading model is inferred from a captured group-colour call.

Invented-mesh tests cover both styles and board sizes, exact native selected-face
RGB under a white atlas, non-letter shoulder occlusion/emissive colour, unchanged side faces and
neighbouring cubes, unchanged source materials and repeated deselection. Existing
pose, Qu, rotation, clipping, mouse entry, pause/lid and scoring checks remain.
The real-data artwork checker additionally renders normal/selected states for
both styles and variants, checks another cube's centre and verifies exact normal
restoration. Its expanded record covers 34 states rather than the preceding 26.
Only authored code, synthetic fixtures, documentation and metadata are committed.

The completed pass builds without compiler warnings. All 71 applicable CTest
checks pass, including all 48 Boggle checks against the restored full install;
ten unrelated id Tech 3 data checks skip. The nine focused renderer cases pass
ASan/UBSan with leak detection disabled for the execution tracer. The expanded
34-state artwork digest is `da97d479b1c88d5f77fa19289f8f2ff0`; its artwork record
and matching fresh-import row change. Resource geometry, gameplay, dictionaries,
AI, fonts and media records remain unchanged. All 737 supplied install files
retain their manifest SHA-256 values. No new game files or re-import are needed.
Windows regression of selected-face colouring and clearing remains pending.
