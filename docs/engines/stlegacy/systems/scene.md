# Star Trek: Legacy: a map's scene, placed, lit and shadowed

> **Status:** partial · **Code:** `src/engines/stlegacy/render/lights.h`, `render/shadow.h`, `render/map_gpu.h`, `render/model_gpu.h` · **Checked against:** `Legacy.exe` 1.0; the English releases 1.0, 1.1 and 1.2, every map · **Confidence:** from the code unless marked

## Overview

A map (`.sol`, [formats/sol.md](../formats/sol.md)) puts each object
where its transform says. The scene's lights are objects too: a directed
light (`dlight`), an ambient light (`ambientlight`), and any object whose
definition gives a point light's colour, a sun among them. Each draw of
an object is given the few lights nearest to reaching it, and the
scene's ambient goes into its material's. Each object big enough on the
screen gets a shadow map of its own, the other objects in its light's
view drawn into it. This page is how the program does those, and what
the viewer's Maps page does in their place on the GPU. The effects that
draw it all are in [effects.md](effects.md).

## How it works

### Placing the objects

In `Legacy.exe` 1.0: the reader `0x486a90`, the writer `0x486e20`, the
world's extent `0x482a60`, `0x4823f0`, `0x482450`.

- **What's read** (`0x486a90`, in order): the entity's id, `pos`
  (through `0x482450`), the team, the 0x28-byte label, the pointer kept
  as an identity, then the transform: 12 floats, three axis rows and the
  position, the position through `0x4823f0`.
- **The object made:** `0x4c78c0` makes one of the definition's class by
  name; `0x4c7d00` gives it the transform, the team and the label, and
  at `0x4c7d59` calls the object's slot 0x78 with the transform, which
  sets its matrix *(inferred)*: what the slot does isn't read.
- **`pos`** is what the writer takes from the object's matrix's position
  (`0x485cf0()+0x24`): the transform's translation again. In every map
  of the install (6,553 objects in 66 maps) the two are the same, the
  axes are of unit length, at right angles and of one handedness: no
  scale, 4,254 of them upright (the y axis (0, 1, 0)).
- **The world's extent** (`0x482a60`): six numbers read into 0x766f08
  (`0x4829d0`), then a flag (0x766ef8). With the flag set the first six
  are kept at 0x766f38 and six more are read; `0x4823f0` then maps x and
  z from the old extent into the new one, a map made for another size
  rescaled *(inferred)*. With it clear, nothing is moved; it is clear
  in all 66 maps of the install. These are
  the "six numbers and a flag" of the world's settings
  ([formats/sol.md](../formats/sol.md)).

The game's axes are Direct3D's, y up and left-handed; the viewer's swap
y and z, so a point's place is (x, z, y).

### The scene's lights

In `Legacy.exe` 1.0: the definition loader near `0x4c8cc0`, the lights
`0x575940`, `0x575a90`, `0x575ac0` (base `0x5758d0`), the scene's
`0x56f860` and `0x56ede0`, GameObject's save `0x489682`.

- **By the definition's name** (the loader, its definition in ebp): one
  named `dlight` (0x6abc20) makes a directed light (`0x575a90`, kind 1
  at [light]+0x100); `ambientlight` (0x6c2874) an ambient one
  (`0x575ac0`, kind 4).
- **By `pointLightColor`** (0x6c2864): any other definition with it makes
  a point light (`0x575940`, kind 2), the colour read as three integers
  (`0x62ca60` with "%d%d%d", `0x62c050`) to +0x104; `pointLightStart`
  (0x6c284c, 1e9 without it) to +0x110 and `pointLightRange` (0x6c283c,
  0 without it) to +0x114. The light is kept at the definition's +8.
- **A map's light colours:** GameObject's save writes `lightColorRed`,
  `lightColorGreen` and `lightColorBlue` (0x6b8a48, 0x6b8a38, 0x6b8a28)
  from the object's +0x1c to +0x24, only where its definition has a
  light. In the install's maps they are each `dlight`'s and
  `ambientlight`'s records 23 to 25 (all 85 and 55 of them), fractions
  of 255 such as 0.2353, taken as the light's colour *(inferred)*: what
  gives them to the light isn't traced.
- **Into the scene** (`0x56f860`, the scene [0x79fe08]; the light, a
  colour and the object's matrix): an ambient light's colour is added to
  the scene's ambient (+0x150 to +0x158); any other becomes an entry
  (`0x56ede0`): the light, the colour, the matrix (its third axis at
  +0x28, its position at +0x34). The callers (`0x5d72f9`, `0x5e0626`)
  pass the light's own colour (+0x104).

### A draw's lights

In `Legacy.exe` 1.0: `0x56a4f0` (called for each object drawn), its
insert `0x56a430`, then `0x567b30` (at `0x56a909`).

The object's centre is put into the world by the draw's matrix. For each
of the scene's lights, a record of the position, the colour, then (+0x18)
the reach, (+0x1c) the fade, a rank and (+0x24) a flag:

- **A directed light:** put 10,000 (0x6b0aa8) behind the centre along
  its third axis, reaching 20,000 whole and fading over 60,000, ranked
  −60,000 (0xc76a6000).
- **A point light:** its range, or three times its start where the range
  is 1 or less (0x6aa858, 0x7447b4); ranked by its distance from the
  centre less its start, its range and the object's radius (+0xb4); kept
  only ranked below 0, so only where it reaches the object's sphere;
  reaching as far as its start, fading over the range.
- **The shadow light** (`[[[0x79fe08]+0xec]+0x14]+0x88`) is ranked
  −FLT_MAX and its flag set: the first light, and the one the effects'
  shadow pass is drawn for ([effects.md](effects.md#lights-and-passes)).
  Which of the scene's lights it is isn't traced.
- **The order:** each put before the first ranked higher (`0x56a430`),
  so a tie keeps the order they came in; at most `g_MaxLights` (0x7447b8,
  3, registered at `0x6a0440`) are given.

### The material's ambient

In `Legacy.exe` 1.0: `0x56a110`.

`Mad3D_MaterialAmbientColor` (index 0x10, set at `0x56a2ff`) is the
scene's ambient times a scale (`[[0x79fe08]+0xec]+0x94`, else 1) plus the
material's own (+0x18 to +0x20), each channel clamped to 0 to 1. The
same function sets the specular lookup (index 38, `0x56a2e5`) from a
table of textures by the material's +0x44 (0x79ed94, filled by name by
`0x591a70`); which texture it is isn't traced.

### The shadows' casters and receivers

In `Legacy.exe` 1.0: each frame `0x581100`; the receiver's test
`0x580230`, the caster's `0x5801c0`, the shadow made `0x580fa0`, a
caster added `0x580eb0`, the planes `0x5803d0`, the drawing `0x5809b0`.

1. **Each receiver** of the list, its size on the screen worked out
   (`0x581193` to `0x5811eb`) and tested by `0x580230` (the class's flags
   at +0x18, +0x2a and its slot 0x18), is given a shadow (`0x580fa0`) with
   a map sized by `0x580080` and a flag (+0x130): under
   `g_fShadowReceiverCutoff` on the screen. The shadows are listed at
   0x7a0ba4 (their count 0x7a0ba8).
2. **Every object of the world** (the list at 0x787084) that may cast
   (`0x5801c0`: its class's flags, its definition's +0x16f, and more) is
   offered to every shadow (`0x580eb0`) with its bounding sphere
   (`0x5710e0`) and a flag of its own (a class whose slot 0x18 says so
   and +0x28 clear, or bits 0x400 and 0x200).
3. **A caster is kept** (`0x580eb0`) unless it's the receiver itself
   (+0x9c), or the shadow is small (+0x130) and it isn't flagged, or its
   sphere lies wholly outside one of six planes (a point and an outward
   normal each, 0x18 bytes, from +0xa0): outside when the centre is
   further than the radius past it. Kept casters are listed at +0x8c
   (their count +0x90).
4. **The planes** (`0x5803d0`): the light's near and far planes along
   its way, then four sides from the view's axes, read in part: the
   sides of the box the map sees *(inferred)*.
5. **The maps drawn** (`0x5809b0`): a small receiver with no casters
   gets none; else each caster drawn by `ZWrite`, then, unless small, the
   receiver itself too.

## In Reluva

- **The lights** (`render/lights.h`): `SceneLight` and its kinds;
  `sceneAmbient()` as `0x56f860` sums the ambient; `gatherLights()` as
  `0x56a4f0` with `LightSettings`' values, `materialAmbient()` as
  `0x56a110`.
- **The casters** (`render/shadow.h`): `castsInto()` is the six planes'
  test, the box the light's view sees (as wide as the receiver's
  sphere, from the near plane to the far); `shadowCasters()` the
  choice of steps 3 and 5, given whether each object casts and is
  flagged (`ShadowObject`).
- **Placing** (`render/model_gpu.h`): `viewerMatrix()`, an object's
  transform as a matrix of the viewer's axes; `GpuModel` draws parts
  (each model once on the GPU) as a scene's objects (`GpuInstance`),
  each with its lights, the scene's ambient, its shadow map and its
  casters, the device's states kept from draw to draw
  ([effects.md](effects.md#in-reluva)).
- **The Maps page on the GPU** (`render/map_gpu.h`, `GpuMap`): each
  object's definition read for its model (its `baseName`, else its own
  name, as `0x4c886f`) and its light; each model loaded once, its first
  level of detail placed by its nodes; the lights in the map's order.
  The whole map seen, or with O the object at the list's top, and the
  keys of the Models page ([viewer.md](viewer.md#in-reluva)).

### Not as the game does it

[KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#effects) and
[UNCONFIRMED.md](../UNCONFIRMED.md#guessed) list them; each is a
stand-in for what isn't traced:

- **The shadow light** is the brightest directed light, else the
  brightest point light.
- **A point light's colour** is its three integers over 255.
- **Every object with a model casts and receives**, none flagged: so a
  receiver under the cutoff gets no map. The program's tests
  (`0x580230`, `0x5801c0`) read the objects' classes, which the viewer
  doesn't make.
- **Each model at its first level of detail**, whatever its distance.
- **Only objects in the view** are given maps; every object casts.

## Sources and checks

- **Where the facts come from:** `Legacy.exe` 1.0's map reader and
  writer (0x486a90, 0x486e20, 0x489682), the world's extent (0x4823f0 to
  0x482a60), the definition loader (0x4c8cc0 to 0x4c8e72), the lights
  (0x5758d0 to 0x575ac0), the scene (0x56ede0, 0x56f860), a draw's
  lights (0x56a110 to 0x56a909), and the shadows (0x5801c0 to 0x5812cf,
  0x5809b0); the maps of the install, read as data for their records'
  types and counts.
- **How it was checked:** `stlegacy.unit.effects`: the lights on lights
  made up (each kind, the ranks, the cap, ties, the shadow light, the
  ambient); the casters on a scene made up on the CPU, and a receiver's
  map of two casters drawn on Mesa's software Vulkan, its pixels against
  what's worked out in the test; an object's place in the viewer's axes
  against its points placed in the game's; every map of the three
  releases drawn on the GPU at Very High (the `gpu` step: counts only),
  and maps looked at. Each new check was broken once and seen to fail.
- **The survey of the maps' objects** (by a script of the scratch
  folder's, not kept): every transform's axes and position, `pos`
  against it, and the light objects' records.

## Open questions

- **Which light casts the shadows** (`[[[0x79fe08]+0xec]+0x14]+0x88`).
- **What gives a map's light colours** to its lights, and whether
  `pointLightColor`'s integers are over 255.
- **The receivers' and casters' tests** (`0x580230`, `0x5801c0`): which
  classes, and the flag a caster is offered with.
- **The four side planes** of `0x5803d0`, read in part.
- **The level of detail** a map's object is drawn at, by its distance.
- **The ambient's scale** (`[[0x79fe08]+0xec]+0x94`) as a map sets it.
