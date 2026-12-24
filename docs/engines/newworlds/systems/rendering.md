# Star Trek: New Worlds: drawing the planet

> **Status:** done · **Code:** `src/engines/newworlds/render/world_view.cpp`, `src/engines/newworlds/render/model_render.cpp`, `src/engines/newworlds/game/planet_data.cpp` · **Checked against:** the exe's code, and recordings of play on each planet type · **Confidence:** from the code unless marked

## Overview

The game draws its planets in software and hands the result to
Direct3D: per-vertex light from a sun that circles the sky, per-vertex
fog, environment-mapped materials, a sky dome and band, decor as models
near the camera and sprites far off. Each planet type has its own record
of these settings.

## How it works

### The planet records

The records are at 0x8294a0 (stride 0x38), built at 0x4e38e0: terrain,
sky id, decor sets, star-system model, ambient sounds, fog, ambient light
and diffuse light; colours are stored as R, G, B. The sky is the models
`skymNN` and `skybNN` from `misc.cat` (the table at 0x65c0d0), textured
from `lbp/txr/sky/skyNN/`, drawn round the eye behind everything. The
volcanic worlds' darkness is their own data (diffuse 0.25).

### Lighting

The game lights per vertex in software (material vtable 0x61d908, slots 9–12).
- **The formula:** each channel is min(1, ambient + diffuse · d), with d = max(0, −(n·L)) (0x513c40; its variants 0x513df0 and 0x513d10 differ only in sign or light). So it's one-sided, with no specular and no second light.
- **Normals:** the models' and tiles' own normals point inward. Flat ground's point down, as do the faces' windings, hence the minus.
- **The colours:** the planet record's ambient (+0x18) and diffuse (+0x1c), copied into the camera (0x501820).
- **The sun:** in world space, 45° up (an X rotation of 0x2000, 0x52cc38). It's turned about z each tick by an angle rising 4/65536 of a turn from 0 (0x844e32, rebuilt at 0x52d4e3): one circle every 16384 ticks, 819 s.
  - Its direction: 45° up, starting due south and turning anticlockwise seen from above. S = 0.707 (sin φ, −cos φ, 1) with φ = 4t/65536 of a turn: the light's z axis, Rz(φ)·Rx(45°) (0x5165a0). The sine helper 0x4eda60 gives cosine first. φ isn't reset per mission (it runs from the program's start); Reluva starts it at the mission's start.
- **Far decor sprites:** lit min(1, ambient + 0.5 · diffuse) (0x501ad5).
- **The clear:** black (the background material, 0x566d1f; Clear at 0x567190). The fog colour doesn't fill it; the sky dome and band are drawn over it.

### Fog

The game fogs in software, per vertex, and hands the result to Direct3D as
vertex fog. It never sets the fog start or end render states.

- **Fogged draw:** renderer vtable 0x624180, slot +0x98 (0x568ed0).
  - It sets FOGCOLOR (render state 0x22).
  - It selects render mode 8 (0x567fc0). Modes 7 and 8 turn FOGENABLE on and set light state FOGMODE to linear (0x568246–0x568278).
  - Each vertex's specular alpha is 255 − 255 × fog. Vertex format 0x1c4.
  - The unfogged draw is slot +0x88 (0x568aa0, format 0x144).
- **The fog value:** computed at 0x5127c0 and its sibling methods, from the vertex's camera depth z.
  - z below the start: 0.
  - z at or past the end: 1.
  - Between: (z − start) / (end − start). The reciprocal is kept at camera +0x27c, set once at 0x5019d4.
- **Splitting meshes:** at 0x50c8b0 each mesh is clipped (0x517e70) at the near plane, the fog start and the far plane. The near part is drawn unfogged and the rest fogged.
- **Distances:** constants written at 0x52baf6–0x52bb47 and passed to the planet camera (0x501820), the same for every planet and zoom:

  | Global | Value | Use |
  |---|---|---|
  | 0x84ad7c | 90112 | far plane, where the fog is complete |
  | 0x84ad80 | 40960 | fog start |
  | 0x84ad84 | 40960 | camera +0xc8, use unknown |
  | 0x84ad88 | 512 | near plane |

  A second camera (0x4e5990: far 90112, fog start 90122, near 0.01) has, in effect, no fog. It is probably the sky or space view.
- **Colour:** the planet record's fog colour (+0x14). 0x4e50f0 scales each channel by 255 and passes it to 0x5108a0, which stores it as a D3DCOLOR at 0x844cc0 (bytes B, G, R). This confirms the planet colours are red, green, blue.

Reluva draws the play views with this fog and far plane (`Rasterizer::setFog`). It fogs a pixel after its shade, except that a see-through texel fogs its own colour before it's blended (`Rasterizer::fogged`), as the game fogs the fragment, so what's behind isn't fogged twice.

### Environment maps

The model descriptions' environment-map records all name glblgame's `ice_env` pair
(sets 0x17000014 and 0x17000018). At 0x4e4d40 the game switches on the
planet's terrain (`[planet record + 0]`, through the jump table at 0x4e4ed8)
and swaps in that planet's own pair:

| Terrain | Pair | Archive |
|---|---|---|
| 1 ice | 0x1700001c, 0x17000020 | `lbp/txr/ice_env.eb0/.eb1` |
| 2 desert | 0x17000034, 0x17000038 | `des_env` |
| 3 volcanic | 0x1700003c, 0x17000040 | `vlc_env` |
| 4 alpine | 0x17000044, 0x17000048 | `alp_env` |
| 5 red | 0x1700002c, 0x17000030 | `red_env` |
| 6 alien | 0x17000024, 0x17000028 | `aln_env` |

Each case also loads one id from the planet's own archive (0x50000ef for
ice, ...), not yet identified.

**The records** (the material loader, 0x5109b0, switches on the kind
through the table at 0x510f98):
- A texture (kind 0x0e and the others): kind, u scale, v scale (floats, 0 in the files), texture set.
- Kind 0x10, 28 bytes (0x510dc7): kind, u scale, v scale, set A (the planet's .eb0), centre 0x8000, radius 0x2000, set B (the planet's .eb1).
- Kind 0x0f, 24 bytes (0x5114a0): the same without set B. Its set is its own map (0x0a000122 on the alpine water and crack tiles), not the planet's.
- Layered kinds 1, 2 and 0x16: a flag, then child A only if the flag is set, then child B. In every use the environment map is child A and a texture child B.

**Drawing** (high confidence):
- Kind 1 (0x512370) draws child A, then child B one step further along a software depth bias (the scale table at 0x66ab24); kinds 2 and 0x16 bias child A back instead. The texture is drawn over the map.
- The map's pass (0x513a50) sets every vertex white, so it is unlit; fog applies as usual. There is one texture stage and no special blend state.
- The texture pass blends by its alpha (SRCALPHA, INVSRCALPHA) only if the texture has alpha. Per pixel: `P = env`, then `P = tex × light × a + P × (1 − a)`.

**Coordinates** (0x514660, 0x514940):
- The view, from the eye to the corner, is reflected in the corner's normal: `r = e − 2(n·e)n`, then turned into world space (z up) by a 3×3 matrix (0x516760).
- Per face: the sum of `rz²` over corners looking up against those looking down picks the half. Up uses set A (.eb0); down uses set B (.eb1) with r negated.
- With C = 0.5 and R = 0.125 of the map's width: `k = 2R / (|r| + rz)`. Inside the circle, `u = C − k·rx` and `v = C − k·ry`; outside it, u and v go to 0 or 1 by the signs of rx and ry. The horizon lands on a circle of radius 0.25.
- Kind 0x0f (0x5143f0, the alpine water and cracks) is different in three ways:
  - **Its reflection:** a level surface, whatever the face: r = (ex, ey, −ez) in world space. It's turned about z by the matrix at 0x8446b0, a plain z rotation whose angle the game tick (0x52d421) lowers by 4/65536 of a turn a tick from none: a whole clockwise turn every 16384 ticks (819 s). It always uses its one map, s = +1.
  - **Unlit:** its pass (0x513810) sets every vertex white.
  - **A tint near the camera:** it blends towards a dark teal (0x0002201a: 2, 32, 26) by f = clamp(g × w).
    - w = (40960 − z) / (40960 − 512).
    - g = 0.98 when the eye looks down at the corner steeper than |d| = π/4, else 0.98 − 1.5887 (π/4 − |d|)². Here d is the up component of the unit view direction; the game compares that cosine with the angle as it stands.
    - Past 40960 the fog takes over.
- **Depth bias (0x5673b0):** the layered kinds scale screen z by a table (0x66ab24, 1.0 at index 0, steps of 0.015). Kind 1 draws child B, the texture, one step nearer; kinds 2 and 0x16 draw child A, the map, one step farther. Either way the texture lies over the map.

**The files:** each .eb0 and .eb1 is 256 × 256 with a 256-colour palette. eb0 has sky at its centre and ground round its edge; eb1 has the ground below at its centre and sky outside.

Reluva follows this, the turn included (`WorldView::setEnvironmentTick`), with two changes from a recording of the game (an alpine lake, still camera):
- **No tint:** the water nearest the camera shows the map's own colours, with no pull towards the teal. The tint likely needed per-vertex fog support the recording's setup didn't use, so Reluva leaves it out.
- **Filtered:** the cloud map shows smooth, not in texels, so Reluva samples it bilinearly, wrapping.
- **The turn, from a longer recording** (four minutes looking down at the lake, camera still): anticlockwise seen from above, as Reluva's, at about one turn in 876 s ± 17 at the exe's default focal (the zoom isn't known, so about ±10%), against the exe's 819 s. No change.

### Decor sprites and sizes

The per-tile decor draw is 0x4fae90.
- **Size:** each object's size is its scenery word's bits 19–22, an index into the scale table at 0x65e130: 0.65, 0.70, … 1.40. The model and its shadow are drawn at that scale (0x516380 scales the transform). The word holds no turn.
- **Slopes (0x4f3650):** as a tile loads, each of its 8 × 8 node middles gets the normal of the highest face over it (0x4f4060, "GetLocalHeightAndGradient"), turned with the tile; (0, 0, 1) where there's none. It's the top surface's, whatever the decor's layer.
- **Slots 0–15 (word bit 16 clear):** the model lies on its node's slope, 5 units out along the normal.
  - Its axes: with s = normalize((0, 1, 0) × n) and f = n × s, model x goes along −s, y along −f and z along n.
  - On flat ground that is a half turn about z.
  - Knocked-down decor (slot − 16) is laid this way too.
- **Slots 16–31:** the model stands upright and unturned at its node. Its matrix is from a table of 16 (map +0x60, by bits 8–11) that the map load sets to identity and nothing changes.
- **The shadow:** always laid on the slope, as slots 0–15.
- **Where:** the node's middle; z is the highest of its layer's node heights (the top surface's for layer bits 3).
- **The two passes:** r is the model's bounds radius × the scale. At 0x501220, with z the depth of the decor's middle:
  - if z − r is within 40960 (camera +0xc8, 0x84ad84), the model and its shadow are drawn in the near pass, clipped at 40960;
  - if z + r reaches 40960 (the fog start), the far pass draws a sprite (0x4ffc80).
- **The sprite:** the slot's texture set from the low-detail table (0x65c9bc: per terrain, 32 slots; `lbp/txr/map/<terrain>/{bush,rock,spec,tree}_l`, 16 × 16 with an alpha layer for its shape).
  - It's a square facing the camera, half r each way round a point r/2 above the decor's base, unlit (white).
  - It's fogged by its depth, and drawn only while its middle lies between 40960 and 90112.
- **Only decor:** tiles' and buildings' "low detail" model description states (and `geo/map/*/lod/*.geo`) are loaded but never drawn; both passes draw the "normal" state.

Reluva follows this (`decorScale`, `decorBillboard` in `gmf.cpp`; slopes by `geoGroundNormal`; heights by layer, `geoLayerHeight`).

### Models and shadows

- **Unit sizes:** STNW.exe draws each object's model at its type's scale, the float each type's constructor hands its model component (0x5d62a0, stored at +0x20, applied to the world transform by 0x516380 at 0x5d7aa4): 1.5 for most combat vehicles (the Romulan armed APC, 0x589844), 2.1 for the Federation ground scout (0x58ba0b), 1.0 for buildings (the Romulan vehicle yard, 0x5949de) and bees. These are `CombatType::scale`. Reluva had drawn every unit at 4 times its model (fitted to one tutorial frame), so a side-by-side recording of R8 showed its Romulan vehicles far too large beside their buildings; units are now drawn at their types' scales, bees at 1. The component scales the model's bounds radius by the same factor, so a unit's size in the rules (`World::radiusOf`: what a shot or meteor hits, a weapon's reach to it, its scans) is now its bounds radius times its type's scale too, as buildings' already was; units had used 0.9 of the radius, and the Orion vehicles 0.5, with no reason recorded.
- **Units' shadows** (K2's recording: large dark patches under the vehicles; traced since, 0x5d7520 -> 0x50a590 -> 0x504510, 0x5004d0, 0x5008e0): not a model drawn at the unit. The unit's shadow model (its `_s` outline, posed by the unit's own matrix) has its up-facing faces' outline dropped straight down along world z; the ground faces inside it are drawn a second time lit by the ambient light alone (the sun's share gone, so the ground in shade, whatever the sun's way), a little nearer (the shadow bias: 1/w x 1.015, 0x66ab24); a see-through unit's shadow keeps the sun's share as it fades (0x5008e0's translucent branch). Only the ground takes them, a flier's falling straight below it. The offset the recording shows is the camera's perspective. Reluva now draws them so: each ground face clipped to each shadow piece it meets and drawn again unlit by the sun.
- **Ground vehicles' bodies raised** (the model component 0x5d63f0 with 0.9 for the ground vehicles' heights, jump tables 0x5d67a4..; the movement, class mask 0x4541100, 0x5fa990: z = ground + depth + radius): a ground vehicle's origin stands 0.9 x (its model's depth below its origin + its radius) over the ground, its shadow dropped straight down under it, so the original's hulls stand clear of their shadows (the phaser tank 515 up, where Reluva had 80). Reluva now stands them so (`raisedBody`), its gun heights and lines of fire too.
- **Buildings stand with their model's origin on their spot** (`WorldView::setBuildings`, `setGhost`). In the recording of F1, the vehicle yard (fvpy_a, its origin 1318 and 748 from its bounds' middle) shows it: the placement ghost is drawn in the model's own facing, the yard put up half a turn round, and the yard rose about half its width aside from where its ghost had been, the pointer (still) midway between the two middles: both turned about the model's origin at the spot. Reluva had centred every model's bounds on the spot, which also put J6/R8's Romulan construction yard (rcy_a, 820 off) out of place against the camera (above). A building's area for picking and decor stays round what's seen of it.
- **Selection marks (traced 2026-11-19, against a recording of selected F1 vehicles):** the object draw (0x5d7110, 0x5d736b-0x5d74d2) puts over a selected object its side's emblem, once while it has any health and once more past each fifth (strict, up to five; one, health aside, without a health component): each a 256 x 256 sprite facing the camera (the quad 32 x 32 at 0x521850, 8 times at 0x500b10), 196 to 452 above a point 20 over the model's top plus a tenth of its height, the row 192 apart along the world's x from the middle out (0, -1, +1, -2, +2); two pictures swapping every 10 paints (0x52d401 -> 0x5de0e0): fed_s / fed_ss, kln_s / kln_ss, rom_hs / rom_hss (the natives' tau_s and the rest in formisc.cat). Reluva had drawn small dashes in a zigzag, and a green bar besides; now the emblems (`WorldView::selectionMark`), the bar kept for a damaged unit not selected. Not traced: their depth test and fog (drawn depth-tested, unfogged), and buildings' marks.

### Star systems and the galaxy

The briefings' star systems and galaxy are models of their own
([geo.md](../formats/geo.md#star-systems)), drawn by their own cameras
([briefings.md](briefings.md)).

- **The galaxy and star system turn once in 12.8 s** (256 ticks at 20 a second): the recordings of F12's 42 s galaxy step and its star system each repeat exactly every 12.8 s. Reluva had read the trace's 256 ticks as 16 s (the galaxy) and counted the star system's at 16 ticks a second; both now 20.
- **The galaxy's eye is half a turn further round** than Reluva's reading of mode 12 (0x5d1f24): fitted frame by frame against J2's galaxy step (the red and blue arms by colour), Reluva's matched the recording only 5.9 s out of phase, the same direction of turn; with the eye half a turn on, within 0.4 s (that remainder may be the step's first frame coming late). The recording also has the eye at its highest at the start, so the half turn is the heading's alone, not the height's. All three recordings start from the same view.
- **The galaxy is lit by the planet's ambient alone.** By the code it is lit as any model (ambient + diffuse x the sun's 0.707), but J2's, F12's and J3's galaxies all average 2.1 over the same box, as F1's (2.3, measured the same way) and J6's do, where the code's light gives 5.6: the ambient alone (0.21) gives 2.0. What keeps the diffuse off isn't found; Reluva follows the recordings (`Mission::drawGalaxy`). Its size matches (Reluva's within 5%); "looks larger in the original" is not borne out.

## In Reluva

`WorldView` (`src/engines/newworlds/render/world_view.cpp`) draws the
ground, decor, sky and objects with Reluva's software rasterizer
(`Rasterizer::setFog`); the materials are `src/engines/newworlds/render/model_render.cpp`
and `src/engines/newworlds/render/model_textures.cpp`; the planet records
are `src/engines/newworlds/game/planet_data.cpp`. The data viewer's maps
page draws a map with its planet's light and sky, unfogged. Tests:
`tests/engines/newworlds/unit/render.cpp`.

## Sources and checks

- **Where the facts come from:** STNW.exe at the addresses given.
- **How it was checked:** against recordings of each planet type
  (November 2026), and the exe's numbers fitted frame by frame where
  noted.
