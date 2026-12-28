# Classic graphics options and Lighting

The original exposes separate Rendering Quality, Lighting and Cube Quality
controls. This pass adds **Lighting** to the launcher's Boggle game options,
default **On**, matching the original Classic default. Disabling it draws the
cube materials without light shading. It requires the installed mesh artwork;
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
currently exposes Lighting and the existing cube-style selection. The original
Low rendering-quality path still needs its own flat-shading comparison and is
not exposed by this pass.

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
original flat shading, palette conversion, filtering and exact Direct3D/device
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
values. Windows regression of the new launcher Lighting checkbox remains pending.
