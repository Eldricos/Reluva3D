# Classic graphics options

The original exposes separate Rendering Quality, Lighting and Cube Quality
controls. The launcher and native Players-screen Graphics page now expose
**Rendering Quality** (High/Low, default
**High**) and **Lighting** (On/Off, default **On**), matching Classic's defaults.
High keeps the existing Gouraud shading; Low uses flat source-face colours.
Disabling lighting draws the cube materials without light shading. It requires the installed mesh artwork;
the flat prototype/fallback retains its existing appearance. No new game files
or re-import are needed.

## Original settings and evidence

The owner's verified `Boggle.exe` SHA-256 is
`5768d2fbdaf5435deb2cc2e076f1756736f0178532195f73b2e19ee114395639`.
The English DLL's All Games graphics page is dialog 10806. Its controls are:

| Setting | Choices / control IDs | Profile key | Classic default |
| --- | --- | --- | --- |
| Rendering Quality | Low 1901 / High 1902 | `RenderingQuality` | High / 1 |
| Lighting | Off 1906 / On 1905 | `Lighting` | On / 1 |
| Cube Quality | Low 1903 / High 1904 | `CubeQuality` | High / 1 |

Dialog 10808 has the same controls plus rotating-rendering options for another
mode. Those extra controls are outside Classic's scope. The native launcher
currently exposes Rendering Quality, Lighting and the existing cube-style
selection. The native Graphics page now reads the three setting groups from this resource;
its outer navigation remains a native wrapper rather than the original Windows
property sheet.

Original configuration at `0x41d8f0` reads all three keys with default 1 for
Classic (mode ID `0x2af9`). The quality starts at `0x80`, adds bit `0x1` for
high rendering quality and bit `0x8` for lighting. Thus high/on is `0x89`, high/off
is `0x81`, low/on is `0x88` and low/off is `0x80`. Nonzero profile values enable
the respective setting. Cube Quality selects `Scripts/Rounded.x` for high and
`Scripts/Die.x` for low. The native cube-style option retains its established
explicit/automatic resource-selection policy.

An isolated external probe executes that original configuration function with
authored profile and mesh-load capture services. All 125 input combinations,
including missing keys/defaults and noncanonical nonzero values, match the
quality flags and selected mesh paths. The original cube-array method at
`0x443680` applies quality to seven groups of every present cube. A second
capture probe checks 64 quality/count/missing-cube cases and 1,372 group uploads.
These establish configuration and delivery, not the original driver's pixels.
Original binaries, disassembly, probe code and observations remain outside Git.

## Native rendering and persistence

`classic_lighting` is a strict `0`/`1` setting and defaults to `1`; malformed
saved values report an error. The launcher persists it in its existing target
configuration. The frontend preserves it when constructing a Classic session.
No original registry/profile files are read or written.

On uses the preceding native Lambert/Gouraud path unchanged. Off bypasses its
normal/directional/ambient/emissive calculation and uses the diffuse group
colour as the texture-modulation colour. Red selected-top material is still
applied before that modulation. Mesh geometry, UVs, clipping, picking, rotations,
word entry and scoring are unaffected. Live play, review and settled cubes in
lid transitions share the same setting through `ClassicArtwork`.

This remains an independently authored software renderer. Specular response,
original tessellation/flat-pixel matching, palette conversion, filtering and exact Direct3D/device
rasterization remain separate comparison work. The owner reports a 32-bit
original VM; detailed active graphics-option values remain useful corroboration.

## Validation

Invented-mesh tests cover both board sizes and mesh styles, exact unlit material
and selected-top RGB, independence from inverted normals/emissive inputs, picking,
and equality between implicit/default On and explicit On. Both lighting states
also run the mouse-entry/scoring flow with selected-pixel assertions.

The supplied-data artwork checker covers 42 states, including On/Off and
normal/selected views for both styles and variants. It checks selection isolation
and exact normal restoration. A separate default-lit digest remains
`da97d479b1c88d5f77fa19289f8f2ff0`, identical to the 34-frame digest recorded for the preceding owner-tested build. The combined On/Off digest is
`75d22d759475a548dd58031848e7ba07`. Only artwork metadata and its imported-copy
row change; geometry, dictionaries, gameplay, AI, fonts and media are unchanged.

The completed pass builds without compiler warnings. All 71 applicable CTest
checks pass, including all 48 Boggle checks against the restored full install;
ten unrelated id Tech 3 data checks skip. The ten renderer cases and two
options cases pass focused ASan/UBSan with leak detection disabled for the
execution tracer. All 737 supplied install files retain their manifest SHA-256
values. The owner subsequently confirmed the launcher Lighting checkbox works.

## Rendering Quality High / Low

`classic_render_quality` accepts only `high` or `low` and defaults to `high`.
The launcher persists it in the existing target configuration, which the frontend
preserves on launch. It is independent of Lighting, cube style and auto-orient.
No original registry or profile files are touched.

High retains the prior native vertex-colour interpolation. Low uses the
fixed-function flat-shading convention: a polygon fan retains its first vertex's
lighting colour. The native triangulator may choose a different ear/diagonal,
so `CubeRenderer::prepare` separately preserves the source face's first normal.
Low then uses its lit material colour across that face's triangles. It does not
recompute the geometry or alter normals used by High. UVs and reciprocal-depth
interpolation, occlusion, clipping, selection and picking keep the same path.
With Lighting Off, constant unlit group colours make High and Low identical.

The original quality flags and seven-group delivery are established by the
125 configuration cases and 64 delivery cases above. Flat colour selection uses
the standard fixed-function first-vertex convention; these original-function
probes do not execute the original Direct3D rasterizer. The owner corroborated
that Low with Lighting On shows two shade levels, visible triangles/blocky parts,
and that High smooths those differences. This is appearance corroboration, not
an exact driver/image oracle. Original triangulation, per-pixel interpolation,
specular response and device-dependent differences remain comparison limits.

Synthetic tests use an invented quad with varying corner normals. They check
constant flat colour across alternate ears, smooth High gradients, unchanged
default High, and identical High/Low unlit output with an asymmetric atlas.
Both variants/styles test quality through live play, results and lid views.
Both lighting/quality combinations also complete mouse-entry/scoring flows.

Real-data coverage now includes 58 states. The High-only 42-state digest remains
`75d22d759475a548dd58031848e7ba07`, and its default-lit subset remains
`da97d479b1c88d5f77fa19289f8f2ff0`. The combined High/Low digest is
`6be04170f7318296f7b60322af60b901`. Only artwork metadata and its imported-copy
row change. Geometry, dictionaries, gameplay, AI, fonts and media are unchanged.

The completed quality pass builds without compiler warnings and passes all 71
applicable CTest checks, including all 48 Boggle checks against the restored
full install; ten unrelated id Tech 3 data checks skip. The eleven renderer
cases and two options cases pass focused ASan/UBSan with leak detection disabled
for the execution tracer. All 737 supplied files retain their manifest SHA-256
values. No re-import, new assets or dependencies are required. The owner subsequently confirmed that the native Rendering Quality control works.

## Players-screen Graphics page

Choose **Graphics (G)** on the native Players screen. The page reads the six
radio controls, three group captions and dialog-unit rectangles from English
dialog 10806. The native outer title, Done/Cancel buttons and number-key hints
are authored navigation; this does not reproduce the complete Windows tabbed
property sheet. Both variants share the Classic All Games graphics controls.

| Group | Choices | Native session value |
| --- | --- | --- |
| Rendering Quality | Low / High | `classic_render_quality=low` / `high` |
| Lighting | Off / On | `classic_lighting=0` / `1` |
| Cube Quality | Low / High | `classic_cube_style=angular` / `rounded` |

Click a radio choice or use 1/2 for rendering, 3/4 for lighting, 5/6 for cubes.
Done/Enter applies for this frontend session, including subsequent rounds and
returns to the menu. Cancel/Escape restores the entire pre-dialog draft.
The launcher continues to provide persistent per-target defaults; this page does
not write launcher configuration or original profiles. The frontend explicitly
transfers all three choices when constructing the next Classic game.

The launcher's Automatic cube policy remains Automatic unless the player
selects a cube radio choice. Its initial indicator reflects the available mesh,
preferring Rounded/High; with neither mesh available neither cube radio is
selected. Choices for missing scripts are disabled. Available but malformed
selected scripts still report their existing load error when gameplay opens.
With an old import that has no graphics template, or installed artwork disabled,
the Graphics button is absent and existing launcher/default behavior remains.
A present malformed graphics template fails explicitly.

The new page uses the existing independently authored paper/radio UI and its
fallback controls. Nonrepeated key presses and left-button presses act on it;
window focus holds and one-navigation-step-per-batch guards match the existing
Classic options modal. The page changes the next game setup, so it does not
interrupt a live round or alter its clocks, scores, AI plans or lid transitions.
No new imports, dependencies or original assets are added.

The completed page builds without compiler warnings and passes all 71 applicable
CTest checks, including all 48 Boggle checks against the complete installation;
ten unrelated id Tech 3 data checks skip. The frontend's 35 cases also pass
focused ASan/UBSan with leak detection disabled for the execution tracer. No
existing game-data metadata or decoded artwork digests change. All 737 supplied
install files retain their manifest SHA-256 values. Original/Master supplied-data
menu-to-play smoke runs pass; their page and board captures remain outside Git.
The owner subsequently confirmed the Players-screen Graphics page works.


The later [normal-length correction](cube-visual-scope.md#normal-length-correction)
normalizes cached lighting directions for High and Low. This intentionally
updates the lit rounded-cube artwork baselines above; angular/unlit rendering,
selection scope, geometry and picking remain unchanged. The correction does
not add an option or change the Graphics page's behavior.


[Native material highlights](specular-lighting.md) now use the supplied specular
RGB and shininess when Lighting is On. High interpolates per-vertex highlights;
Low retains the source face's first-vertex highlight. Lighting Off disables both
diffuse lighting and highlights. No additional graphics option is introduced.
The exact original specular model remains a comparison limit.
